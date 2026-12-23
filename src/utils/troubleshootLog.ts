import type { CompileResult, EnvInfo } from "../types";

export interface RestorePoint {
  id: number;
  label: string;
  filename: string;
  code: string;
  savedAt: string;
}

export function buildTroubleshootLog(params: {
  filename: string;
  source: string;
  command: string;
  optLevel: number;
  result: CompileResult | null;
  env: EnvInfo | null;
  restorePoints: RestorePoint[];
  apiError: string | null;
}): string {
  const { filename, source, command, optLevel, result, env, restorePoints, apiError } = params;
  const sep = "================================================================================";
  const sub = "--------------------------------------------------------------------------------";

  const lines: string[] = [
    sep,
    "Atto-Lang Troubleshooting Log File (.txt)",
    "Created & Developed Alex D Mills",
    "An Original AI-Powered Application",
    "© 2026 All Rights Reserved. No Unauthorized Copying or Redistribution.",
    sep,
    `Generated At      : ${new Date().toISOString()}`,
    `Active File       : ${filename}`,
    `Compiler Command  : attoc ${command} -O${optLevel}`,
    `Compiler Version  : ${result?.version ?? env?.attocVersion ?? "unknown"}`,
    `Platform          : ${env?.platform ?? "unknown"}`,
    `Host C++ Compiler : ${env?.gpp ?? "unknown"}`,
    `LLVM Status       : ${env?.llvmConfig ?? "unknown"}`,
    `CMake Status      : ${env?.cmake ?? "unknown"}`,
    `Python Status     : ${env?.python ?? "unknown"}`,
    `Node Version      : ${env?.node ?? "unknown"}`,
    "",
    sub,
    "1. COMPILATION SUMMARY",
    sub,
  ];

  if (apiError) {
    lines.push(`Server / API Error : ${apiError}`);
  }

  if (result) {
    lines.push(
      `Status             : ${result.ok ? "PASSED (OK)" : "FAILED (ERRORS FOUND)"}`,
      `Duration           : ${result.durationMs.toFixed(3)} ms`,
      `Token Count        : ${result.tokenCount}`,
      `Errors             : ${result.errorCount}`,
      `Warnings           : ${result.warningCount}`,
      `Exit Code          : ${result.exitCode}`,
      `VM Steps Executed  : ${result.stepsExecuted}`,
      `Target Triple      : ${result.target}`,
      `LLVM API Linked    : ${result.llvmApiLinked ? "Yes" : "No (Built-in Emitter)"}`,
      `IR Instructions    : ${result.optStats.instructionsBefore} -> ${result.optStats.instructionsAfter}`,
      `Constants Folded   : ${result.optStats.constantsFolded}`,
      `Algebraic Rewrites : ${result.optStats.algebraicSimplifications}`,
      `Copies Propagated  : ${result.optStats.copiesPropagated}`,
      `Dead Code Removed  : ${result.optStats.deadCodeRemoved}`
    );
    if (result.buildMessage) {
      lines.push(`Native Build Info  : ${result.buildMessage}`);
    }
  } else {
    lines.push("No compilation result recorded yet.");
  }

  lines.push("", sub, "2. DIAGNOSTICS (ERRORS & WARNINGS)", sub);
  if (result && result.diagnostics.length > 0) {
    result.diagnostics.forEach((d, idx) => {
      lines.push(
        `[${idx + 1}] ${d.severity.toUpperCase()} ${d.code} (${d.stage}) at ${d.file}:${d.line}:${d.column}`,
        `    Message    : ${d.message}`
      );
      if (d.sourceLine) {
        lines.push(`    Source     : ${d.sourceLine}`);
      }
      if (d.suggestion) {
        lines.push(`    Suggestion : ${d.suggestion}`);
      }
      lines.push("");
    });
  } else {
    lines.push("None (0 errors, 0 warnings).");
  }

  lines.push("", sub, "3. STANDARD OUTPUT (STDOUT)", sub);
  lines.push(
    result?.command === "build" && result.nativeRunStdout !== undefined
      ? result.nativeRunStdout || "(empty)"
      : result?.stdout || "(empty)"
  );

  lines.push("", sub, "4. RESTORE POINTS HISTORY (LAST 5 BACKUPS)", sub);
  if (restorePoints.length === 0) {
    lines.push("No rollback restore points captured yet.");
  } else {
    restorePoints.forEach((rp, idx) => {
      lines.push(
        `[${idx + 1}] ${rp.label} | File: ${rp.filename} | Saved: ${rp.savedAt} | Lines: ${rp.code.split("\n").length}`
      );
    });
  }

  lines.push("", sub, `5. ACTIVE SOURCE CODE (${filename})`, sub);
  source.split("\n").forEach((line, idx) => {
    lines.push(`${String(idx + 1).padStart(4, " ")} | ${line}`);
  });

  if (result?.llvmIr) {
    lines.push("", sub, "6. GENERATED LLVM IR (.ll)", sub);
    lines.push(result.llvmIr);
  }

  lines.push("", sep, "END OF TROUBLESHOOT LOG", sep);

  // Use CRLF (\r\n) so the file opens cleanly in Windows Notepad
  return lines.join("\r\n");
}
