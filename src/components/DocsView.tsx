import React from "react";
import type { EnvInfo } from "../types";

interface DocsViewProps {
  env: EnvInfo | null;
}

const PIPELINE_STAGES = [
  { step: "01", title: "Source (.atto)", sub: "SourceManager" },
  { step: "02", title: "Lexer", sub: "Tokens & Spans" },
  { step: "03", title: "Parser", sub: "Typed AST" },
  { step: "04", title: "Semantic", sub: "Types & Scopes" },
  { step: "05", title: "AttoIR", sub: "3-Address IR" },
  { step: "06", title: "Optimizer", sub: "-O0 / -O1 / -O2" },
  { step: "07", title: "LLVM IR", sub: ".ll & API Hook" },
  { step: "08", title: "Target", sub: "Binary / VM" },
];

const MATRIX_ROWS = [
  { module: "C++20 Compiler Core (attoc)", status: "Implemented", detail: "Compiled with GCC 12.2.0 (-std=c++20)" },
  { module: "Lexer & Source Manager", status: "Implemented", detail: "Line/col spans, comments, escape handling" },
  { module: "Recursive-Descent Parser & AST", status: "Implemented", detail: "Precedence climbing, error recovery, JSON dump" },
  { module: "Semantic Analyzer & Type Checker", status: "Implemented", detail: "Scoped symbol table, const checks, warnings" },
  { module: "AttoIR & Optimization Engine", status: "Implemented", detail: "Constant folding, propagation, algebraic, DCE" },
  { module: "LLVM IR (.ll) Text Emitter", status: "Implemented", detail: "Emits struct types, SSA ops, branches, globals" },
  { module: "LLVM C++20 API Backend", status: "Flag-Gated", detail: "Ready behind -DATTOLANG_ENABLE_LLVM=ON" },
  { module: "Native Linux Executable (attoc build)", status: "Implemented", detail: "Lowers .atto to C++20 and links via g++" },
  { module: "AttoVM Runtime & Step Debugger", status: "Implemented", detail: "Breakpoints, call stack, locals trace frames" },
  { module: "Optional Gemini AI Assistant", status: "Implemented", detail: "Server-side only; compiler runs offline without AI" },
  { module: "LLDB DWARF Debug Symbols", status: "Planned", detail: "Requires llvm::DIBuilder linkage" },
  { module: "Java Interoperability (JNI Bridge)", status: "Planned", detail: "Documented ABI strategy in docs/JAVA-INTEROPERABILITY.md" },
  { module: "WebAssembly Target (wasm32)", status: "Planned", detail: "Requires LLVM WebAssembly target backend" },
];

export const DocsView: React.FC<DocsViewProps> = ({ env }) => {
  return (
    <div className="space-y-10 max-w-5xl">
      {/* Header */}
      <section className="space-y-3 pb-6 border-b border-slate-200 dark:border-[#232f44]">
        <h1 className="text-3xl font-bold tracking-tight text-red-600 dark:text-red-500" style={{ textWrap: "balance" }}>
          Atto-Lang Compiler Ecosystem
        </h1>
        <p className="text-[15px] text-slate-600 dark:text-slate-400 leading-relaxed max-w-3xl">
          An original, statically typed programming language (<code className="font-mono text-xs">.atto</code>) and independent C++20 compiler (<code className="font-mono text-xs">attoc</code>) created &amp; developed by Alex D Mills. An Original AI-Powered Application.
        </p>
        <div className="text-[13px] text-slate-500 dark:text-slate-400 flex flex-wrap items-center gap-x-3 gap-y-1">
          <span>Created &amp; Developed Alex D Mills</span>
          <span aria-hidden="true">·</span>
          <span>Language Spec v0.1.0</span>
          <span aria-hidden="true">·</span>
          <span>© 2026 All Rights Reserved.</span>
          <span aria-hidden="true">·</span>
          <a
            href="https://github.com/Arunk9626/Atto-Lang-Intelligence-Compiler"
            target="_blank"
            rel="noreferrer"
            className="text-blue-700 dark:text-blue-400 hover:underline"
          >
            GitHub Repository
          </a>
        </div>
      </section>

      {/* Pipeline Architecture */}
      <section className="space-y-4">
        <h2 className="text-lg font-semibold text-slate-900 dark:text-slate-100">
          01. Compiler Pipeline Architecture
        </h2>
        <div className="overflow-x-auto pb-2">
          <div className="flex items-stretch gap-2 min-w-[780px]">
            {PIPELINE_STAGES.map((stage, i) => (
              <React.Fragment key={stage.step}>
                <div className="flex-1 p-3 bg-white dark:bg-[#111827] border border-slate-200 dark:border-[#232f44] rounded-lg">
                  <div className="text-[11px] font-mono text-slate-400 tabular-nums">{stage.step}</div>
                  <div className="text-[13px] font-semibold text-slate-900 dark:text-slate-100 mt-1">
                    {stage.title}
                  </div>
                  <div className="text-[11px] text-slate-500 dark:text-slate-400 mt-0.5">
                    {stage.sub}
                  </div>
                </div>
                {i < PIPELINE_STAGES.length - 1 && (
                  <div className="flex items-center text-slate-400 dark:text-slate-600 text-sm shrink-0">
                    →
                  </div>
                )}
              </React.Fragment>
            ))}
          </div>
        </div>
      </section>

      {/* Live Toolchain Inspection */}
      <section className="space-y-3">
        <h2 className="text-lg font-semibold text-slate-900 dark:text-slate-100">
          02. Active Environment Toolchain
        </h2>
        <div className="bg-white dark:bg-[#111827] border border-slate-200 dark:border-[#232f44] rounded-lg overflow-hidden">
          <table className="w-full text-left border-collapse text-[13px]">
            <tbody className="divide-y divide-slate-100 dark:divide-[#1e293b]">
              <tr>
                <td className="px-4 py-2.5 font-medium text-slate-600 dark:text-slate-400 w-52">attoc Binary</td>
                <td className="px-4 py-2.5 font-mono text-[12px] text-slate-900 dark:text-slate-100">{env?.attocVersion ?? "Checking..."}</td>
              </tr>
              <tr>
                <td className="px-4 py-2.5 font-medium text-slate-600 dark:text-slate-400">C++20 Compiler</td>
                <td className="px-4 py-2.5 font-mono text-[12px] text-slate-900 dark:text-slate-100">{env?.gpp ?? "Checking..."}</td>
              </tr>
              <tr>
                <td className="px-4 py-2.5 font-medium text-slate-600 dark:text-slate-400">LLVM Development Tools</td>
                <td className="px-4 py-2.5 font-mono text-[12px] text-slate-900 dark:text-slate-100">{env?.llvmConfig ?? "Checking..."}</td>
              </tr>
              <tr>
                <td className="px-4 py-2.5 font-medium text-slate-600 dark:text-slate-400">CMake</td>
                <td className="px-4 py-2.5 font-mono text-[12px] text-slate-900 dark:text-slate-100">{env?.cmake ?? "Checking..."}</td>
              </tr>
              <tr>
                <td className="px-4 py-2.5 font-medium text-slate-600 dark:text-slate-400">Python Automation</td>
                <td className="px-4 py-2.5 font-mono text-[12px] text-slate-900 dark:text-slate-100">{env?.python ?? "Checking..."}</td>
              </tr>
              <tr>
                <td className="px-4 py-2.5 font-medium text-slate-600 dark:text-slate-400">Platform</td>
                <td className="px-4 py-2.5 font-mono text-[12px] text-slate-900 dark:text-slate-100">{env?.platform ?? "Checking..."}</td>
              </tr>
            </tbody>
          </table>
        </div>
      </section>

      {/* Honest Implementation Status Matrix */}
      <section className="space-y-3">
        <h2 className="text-lg font-semibold text-slate-900 dark:text-slate-100">
          03. Implementation &amp; Roadmap Matrix
        </h2>
        <div className="bg-white dark:bg-[#111827] border border-slate-200 dark:border-[#232f44] rounded-lg overflow-hidden">
          <table className="w-full text-left border-collapse text-[13px]">
            <thead>
              <tr className="border-b border-slate-200 dark:border-[#232f44] bg-slate-50/70 dark:bg-[#0d1422] text-[12px] font-medium text-slate-500 dark:text-slate-400">
                <th className="px-4 py-2.5">Module</th>
                <th className="px-4 py-2.5 w-32">Status</th>
                <th className="px-4 py-2.5">Verification Notes</th>
              </tr>
            </thead>
            <tbody className="divide-y divide-slate-100 dark:divide-[#1e293b]">
              {MATRIX_ROWS.map((row) => (
                <tr key={row.module}>
                  <td className="px-4 py-2.5 font-medium text-slate-900 dark:text-slate-100">{row.module}</td>
                  <td className="px-4 py-2.5 whitespace-nowrap">
                    <span
                      className={`text-[12px] font-medium ${
                        row.status === "Implemented"
                          ? "text-emerald-700 dark:text-emerald-400"
                          : row.status === "Flag-Gated"
                          ? "text-blue-700 dark:text-blue-400"
                          : "text-slate-500 dark:text-slate-400"
                      }`}
                    >
                      {row.status}
                    </span>
                  </td>
                  <td className="px-4 py-2.5 text-slate-600 dark:text-slate-400">{row.detail}</td>
                </tr>
              ))}
            </tbody>
          </table>
        </div>
      </section>

      {/* Syntax Reference */}
      <section className="space-y-3">
        <h2 className="text-lg font-semibold text-slate-900 dark:text-slate-100">
          04. Quick CLI &amp; Syntax Reference
        </h2>
        <div className="grid grid-cols-1 md:grid-cols-2 gap-4">
          <pre className="p-4 rounded-lg bg-slate-950 text-slate-100 font-mono text-[12px] leading-6 overflow-x-auto atto-scroll">
{`attoc --version
attoc --help
attoc check examples/hello.atto
attoc compile examples/hello.atto -o hello.ll
attoc build examples/hello.atto -o hello_bin
attoc emit-ir examples/fibonacci.atto -O2
attoc optimize examples/optimizer_demo.atto -O2
attoc run examples/structs.atto
attoc debug examples/fibonacci.atto --breakpoint 5`}
          </pre>
          <pre className="p-4 rounded-lg bg-slate-950 text-slate-100 font-mono text-[12px] leading-6 overflow-x-auto atto-scroll">
{`struct Point { x: int; y: int; }

fn add(a: int, b: int) -> int {
    return a + b;
}

fn main() -> int {
    const version: int = 1;
    let p: Point = Point { x: 2, y: 5 };
    println("sum:", add(p.x, p.y));
    return 0;
}`}
          </pre>
        </div>
      </section>
    </div>
  );
};
