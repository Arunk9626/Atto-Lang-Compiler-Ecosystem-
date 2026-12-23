import "dotenv/config";
import express from "express";
import fs from "fs";
import path from "path";
import os from "os";
import { execFile } from "child_process";
import { promisify } from "util";
import { createServer as createViteServer } from "vite";
import { GoogleGenAI } from "@google/genai";

const execFileAsync = promisify(execFile);

const PORT = 3000;
const ROOT_DIR = process.cwd();
const ATTOC_BIN = path.join(ROOT_DIR, "build", "attoc");
const TESTS_BIN = path.join(ROOT_DIR, "build", "atto_tests");

const ALLOWED_COMMANDS = new Set([
  "check",
  "compile",
  "build",
  "emit-ir",
  "optimize",
  "run",
  "debug",
]);

const BROWSABLE_ROOTS = new Set([
  "compiler",
  "examples",
  "tests",
  "docs",
  "tools",
  "CMakeLists.txt",
  "README.md",
  "CHANGELOG.md",
]);

const ai = process.env.GEMINI_API_KEY
  ? new GoogleGenAI({
      apiKey: process.env.GEMINI_API_KEY,
      httpOptions: { headers: { "User-Agent": "aistudio-build" } },
    })
  : null;

async function safeExec(cmd: string, args: string[], timeoutMs = 8000) {
  try {
    const { stdout, stderr } = await execFileAsync(cmd, args, {
      timeout: timeoutMs,
      maxBuffer: 4 * 1024 * 1024,
    });
    return { ok: true, stdout, stderr, code: 0 };
  } catch (err: unknown) {
    const e = err as { stdout?: string; stderr?: string; code?: number; message?: string };
    return {
      ok: false,
      stdout: e.stdout ?? "",
      stderr: e.stderr ?? e.message ?? "",
      code: typeof e.code === "number" ? e.code : 1,
    };
  }
}

async function main() {
  const app = express();
  app.use(express.json({ limit: "256kb" }));

  // Environment & real toolchain inspection
  app.get("/api/environment", async (_req, res) => {
    const [attocVer, gppVer, cmakeVer, llvmVer, pyVer] = await Promise.all([
      fs.existsSync(ATTOC_BIN) ? safeExec(ATTOC_BIN, ["--version"]) : Promise.resolve({ ok: false, stdout: "", stderr: "not built", code: 1 }),
      safeExec("g++", ["--version"]),
      safeExec("cmake", ["--version"]),
      safeExec("llvm-config", ["--version"]),
      safeExec("python3", ["--version"]),
    ]);

    res.json({
      attocBuilt: attocVer.ok,
      attocVersion: attocVer.stdout.trim() || "Unavailable",
      gpp: gppVer.ok ? gppVer.stdout.split("\n")[0].trim() : "Not installed",
      cmake: cmakeVer.ok ? cmakeVer.stdout.split("\n")[0].trim() : "Not installed in container",
      llvmConfig: llvmVer.ok ? llvmVer.stdout.trim() : "Not installed (using built-in LLVM IR emitter)",
      python: pyVer.ok ? pyVer.stdout.trim() : "Not installed",
      node: process.version,
      aiConfigured: Boolean(process.env.GEMINI_API_KEY),
      platform: `${os.platform()} ${os.arch()}`,
    });
  });

  // Load real .atto example files from /examples
  app.get("/api/examples", (_req, res) => {
    const dir = path.join(ROOT_DIR, "examples");
    if (!fs.existsSync(dir)) {
      res.json({ examples: [] });
      return;
    }
    const files = fs
      .readdirSync(dir)
      .filter((f) => f.endsWith(".atto"))
      .sort()
      .map((filename) => {
        const content = fs.readFileSync(path.join(dir, filename), "utf-8");
        const firstLine = content.split("\n")[0].replace(/^\/\/\s*/, "").trim();
        return {
          name: filename,
          title: firstLine || filename,
          content,
        };
      });
    res.json({ examples: files });
  });

  // Real compiler pipeline execution via compiled C++20 `attoc` binary
  app.post("/api/attoc/compile", async (req, res) => {
    if (!fs.existsSync(ATTOC_BIN)) {
      res.status(503).json({ ok: false, error: "C++20 attoc binary is not built yet." });
      return;
    }
    const {
      source,
      filename = "main.atto",
      command = "run",
      optLevel = 1,
      target = "x86_64-pc-linux-gnu",
      breakpoints = [],
      includeTokens = true,
      includeAst = true,
    } = req.body ?? {};

    if (typeof source !== "string" || source.length > 100_000) {
      res.status(400).json({ ok: false, error: "Source code must be a string under 100 KB." });
      return;
    }
    const safeCmd = ALLOWED_COMMANDS.has(command) ? command : "run";
    const safeOpt = [0, 1, 2].includes(Number(optLevel)) ? Number(optLevel) : 1;
    const safeName = path.basename(String(filename)).replace(/[^a-zA-Z0-9._-]/g, "_") || "main.atto";
    const safeTarget = String(target).replace(/[^a-zA-Z0-9._-]/g, "") || "x86_64-pc-linux-gnu";

    const tmpDir = fs.mkdtempSync(path.join(os.tmpdir(), "attoc-"));
    const srcPath = path.join(tmpDir, safeName.endsWith(".atto") ? safeName : `${safeName}.atto`);
    const outPath = path.join(tmpDir, "attoc_out");

    try {
      fs.writeFileSync(srcPath, source, "utf-8");
      const args: string[] = [safeCmd, srcPath, `-O${safeOpt}`, "--target", safeTarget, "--json"];
      if (includeTokens) args.push("--tokens");
      if (includeAst) args.push("--ast");
      if (safeCmd === "build" || safeCmd === "compile") {
        args.push("-o", outPath);
      }
      if (safeCmd === "debug" && Array.isArray(breakpoints)) {
        for (const bp of breakpoints.slice(0, 32)) {
          const n = Number(bp);
          if (Number.isInteger(n) && n > 0 && n < 10000) {
            args.push("--breakpoint", String(n));
          }
        }
      }

      const result = await safeExec(ATTOC_BIN, args, 10000);
      const rawOut = result.stdout.trim();
      if (!rawOut) {
        res.status(500).json({ ok: false, error: result.stderr || "attoc produced no output." });
        return;
      }

      const parsed = JSON.parse(rawOut);
      // Clean display filename
      parsed.file = safeName;

      // If `build` succeeded, also execute the compiled native binary once to verify output
      if (safeCmd === "build" && parsed.builtNative && fs.existsSync(outPath)) {
        const binRun = await safeExec(outPath, [], 5000);
        parsed.nativeRunStdout = binRun.stdout;
        parsed.nativeRunExitCode = binRun.code;
        parsed.nativeRunSizeBytes = fs.statSync(outPath).size;
      }

      res.json(parsed);
    } catch (err: unknown) {
      const msg = err instanceof Error ? err.message : "Failed to run attoc.";
      res.status(500).json({ ok: false, error: msg });
    } finally {
      fs.rmSync(tmpDir, { recursive: true, force: true });
    }
  });

  // Real C++20 unit test runner
  app.post("/api/tests/run", async (_req, res) => {
    if (!fs.existsSync(TESTS_BIN)) {
      res.status(503).json({ ok: false, error: "Test runner binary build/atto_tests not found." });
      return;
    }
    const out = await safeExec(TESTS_BIN, ["--json"], 10000);
    try {
      const data = JSON.parse(out.stdout.trim());
      res.json({
        ...data,
        executedAt: new Date().toISOString(),
        command: "./build/atto_tests --json",
        environment: `GCC 12.2.0 / ${os.platform()} ${os.arch()}`,
      });
    } catch {
      res.status(500).json({ ok: false, error: out.stderr || "Failed to parse test suite JSON." });
    }
  });

  // Browse real repository files safely
  app.get("/api/repo/tree", (_req, res) => {
    const entries: Array<{ path: string; type: "file" | "dir"; size: number }> = [];

    const walk = (rel: string) => {
      const abs = path.join(ROOT_DIR, rel);
      if (!fs.existsSync(abs)) return;
      const st = fs.statSync(abs);
      if (st.isFile()) {
        entries.push({ path: rel.replace(/\\/g, "/"), type: "file", size: st.size });
        return;
      }
      if (st.isDirectory()) {
        const children = fs.readdirSync(abs).sort();
        for (const c of children) {
          if (c.startsWith(".") || c === "node_modules" || c === "build") continue;
          walk(path.join(rel, c));
        }
      }
    };

    for (const rootItem of BROWSABLE_ROOTS) {
      walk(rootItem);
    }
    res.json({ files: entries });
  });

  app.get("/api/repo/file", (req, res) => {
    const rel = String(req.query.path ?? "");
    const normalized = path.normalize(rel).replace(/^(\.\.(\/|\\|$))+/, "");
    const top = normalized.split(path.sep)[0];
    if (!normalized || !BROWSABLE_ROOTS.has(top)) {
      res.status(403).json({ error: "Access to requested file path is not allowed." });
      return;
    }
    const abs = path.resolve(ROOT_DIR, normalized);
    if (!abs.startsWith(ROOT_DIR) || !fs.existsSync(abs) || !fs.statSync(abs).isFile()) {
      res.status(404).json({ error: "File not found." });
      return;
    }
    const content = fs.readFileSync(abs, "utf-8");
    res.json({ path: normalized.replace(/\\/g, "/"), content });
  });

  // Optional Server-Side Gemini AI Coding & Debugging Assistant
  app.post("/api/ai/assist", async (req, res) => {
    if (!ai) {
      res.status(503).json({
        ok: false,
        error: "AI Assistant is optional and requires GEMINI_API_KEY in Settings > Secrets. The core AttoLang compiler works fully without it.",
      });
      return;
    }
    const {
      task = "explain_errors",
      prompt = "",
      source = "",
      diagnostics = [],
      llvmIr = "",
    } = req.body ?? {};

    if (typeof source !== "string" || source.length > 40_000) {
      res.status(400).json({ ok: false, error: "Invalid source payload." });
      return;
    }

    const specSummary = `
Official AttoLang v0.1.0 Syntax (NEVER invent unsupported syntax):
- Extension: .atto, Comments: // and /* */
- Types: int, float, bool, string, void, [T], struct Name { field: type; }
- Declarations: let x: int = 10; | const PI: float = 3.14; | fn add(a: int, b: int) -> int { return a + b; }
- Control flow: if (cond) { ... } else { ... } | while (cond) { ... } | for (let i: int = 0; i < n; i = i + 1) { ... } | break; | continue; | return expr;
- Struct literals: Point { x: 2, y: 5 } | Field access: p.x
- Arrays: let a: [int] = [1, 2, 3]; | Indexing: a[0]
- Built-in stdlib ONLY: print, println, abs, min, max, pow, sqrt, floor, ceil, len, substr, upper, lower, contains, to_string, to_int, to_float, push, assert
- No classes, no exceptions/try-catch, no generics, no lambdas, no match expressions.
`.trim();

    const systemInstruction = `You are the optional AttoLang AI Coding & Debugging Assistant built for the AttoLang v0.1.0 compiler (attoc). Created & Developed Alex D Mills. An Original AI-Powered Application.
Strictly obey the official AttoLang v0.1.0 specification below:
${specSummary}

Rules:
1. Give concise, accurate technical explanations of AttoLang syntax, compiler errors, warnings, optimization opportunities, or LLVM IR.
2. When providing corrected code, put ONLY complete, valid AttoLang code inside the "suggestedCode" JSON field (or empty string "" if no code edit is needed).
3. Always state clearly that suggested fixes should be compiled and verified with attoc before trusting them.`;

    const userInput = [
      `Task mode: ${String(task)}`,
      prompt ? `Developer question: ${String(prompt).slice(0, 2000)}` : "",
      `Current .atto source:\n\`\`\`atto\n${source}\n\`\`\``,
      Array.isArray(diagnostics) && diagnostics.length > 0
        ? `Compiler diagnostics:\n${JSON.stringify(diagnostics.slice(0, 20), null, 2)}`
        : "Compiler diagnostics: none",
      llvmIr ? `LLVM IR excerpt:\n\`\`\`llvm\n${String(llvmIr).slice(0, 4000)}\n\`\`\`` : "",
    ]
      .filter(Boolean)
      .join("\n\n");

    try {
      const interaction = await ai.interactions.create({
        model: "gemini-helium",
        system_instruction: systemInstruction,
        input: userInput,
        store: false,
        response_format: {
          type: "text",
          mime_type: "application/json",
          schema: {
            type: "object",
            properties: {
              summary: { type: "string", description: "Clear 1-2 sentence summary." },
              explanation: { type: "string", description: "Detailed explanation grounded in AttoLang v0.1.0." },
              suggestedCode: { type: "string", description: "Complete updated .atto source code if proposing a fix, otherwise empty string." },
              keyNotes: {
                type: "array",
                items: { type: "string" },
                description: "2-4 concise bullet takeaways or optimization notes.",
              },
            },
            required: ["summary", "explanation", "suggestedCode", "keyNotes"],
          },
        },
      });

      const rawText = interaction.output_text?.trim() || "{}";
      const parsed = JSON.parse(rawText);
      res.json({
        ok: true,
        verified: false,
        model: "gemini-helium",
        ...parsed,
      });
    } catch (err: unknown) {
      const msg = err instanceof Error ? err.message : "AI assistant request failed.";
      res.status(500).json({ ok: false, error: msg });
    }
  });

  // Dev vs production serving
  if (process.env.NODE_ENV === "production") {
    const distDir = path.join(ROOT_DIR, "dist");
    app.use(express.static(distDir));
    app.get("*", (_req, res) => {
      res.sendFile(path.join(distDir, "index.html"));
    });
  } else {
    const vite = await createViteServer({
      server: { middlewareMode: true },
      appType: "spa",
    });
    app.use(vite.middlewares);
  }

  app.listen(PORT, "0.0.0.0", () => {
    console.log(`AttoLang Workbench server listening on http://localhost:${PORT}`);
  });
}

main().catch((err) => {
  console.error("Server failed to start:", err);
  process.exit(1);
});
