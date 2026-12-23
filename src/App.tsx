import React, { useCallback, useEffect, useState } from "react";
import {
  AlertCircle,
  AlertTriangle,
  Check,
  CheckCircle2,
  Copy,
  Download,
  FileText,
  History,
  Loader2,
  Moon,
  Play,
  Save,
  Sun,
  Undo2,
} from "lucide-react";
import type {
  AttocCommand,
  CompileResult,
  EnvInfo,
  ExampleFile,
  TestSuiteResult,
} from "./types";
import { CodeEditor } from "./components/CodeEditor";
import { AstTree } from "./components/AstTree";
import { DebuggerView } from "./components/DebuggerView";
import { TestsView } from "./components/TestsView";
import { RepoView } from "./components/RepoView";
import { DocsView } from "./components/DocsView";
import { AiAssistantPanel } from "./components/AiAssistantPanel";
import { buildTroubleshootLog, type RestorePoint } from "./utils/troubleshootLog";

type ViewId = "workbench" | "debugger" | "tests" | "repository" | "docs";
type InspectorTab =
  | "output"
  | "diagnostics"
  | "llvm"
  | "attoir"
  | "optimizer"
  | "ast"
  | "tokens"
  | "symbols"
  | "ai";

const DEFAULT_FALLBACK_CODE = `// HelloAtto — Atto-Lang Introductory Example
// Created & Developed Alex D Mills
// An Original AI-Powered Application

fn greet(name: string) -> string {
    return "Hello, " + name + " from Atto-Lang!";
}

fn main() -> int {
    let language: string = "Atto-Lang";
    const year: int = 2026;
    println(greet(language));
    println("Compiler ecosystem year:", year);
    println("Length of name:", len(language));
    return 0;
}
`;

const COMMAND_OPTIONS: Array<{ id: AttocCommand; label: string }> = [
  { id: "run", label: "run" },
  { id: "check", label: "check" },
  { id: "compile", label: "compile" },
  { id: "build", label: "build" },
  { id: "emit-ir", label: "emit-ir" },
  { id: "optimize", label: "optimize" },
  { id: "debug", label: "debug" },
];

export default function App() {
  const [dark, setDark] = useState(false);
  const [view, setView] = useState<ViewId>("workbench");
  const [inspectorTab, setInspectorTab] = useState<InspectorTab>("output");

  const [env, setEnv] = useState<EnvInfo | null>(null);
  const [examples, setExamples] = useState<ExampleFile[]>([]);
  const [filename, setFilename] = useState("hello.atto");
  const [source, setSource] = useState(DEFAULT_FALLBACK_CODE);
  const [command, setCommand] = useState<AttocCommand>("run");
  const [optLevel, setOptLevel] = useState<0 | 1 | 2>(1);
  const [irMode, setIrMode] = useState<"opt" | "raw">("opt");

  const [compiling, setCompiling] = useState(false);
  const [result, setResult] = useState<CompileResult | null>(null);
  const [apiError, setApiError] = useState<string | null>(null);

  const [breakpoints, setBreakpoints] = useState<Set<number>>(new Set());
  const [debugFrameIndex, setDebugFrameIndex] = useState(0);
  const [highlightLine, setHighlightLine] = useState<number | null>(null);

  const [testSuite, setTestSuite] = useState<TestSuiteResult | null>(null);
  const [testing, setTesting] = useState(false);

  const [copiedIr, setCopiedIr] = useState(false);
  const [aiPresetTask, setAiPresetTask] = useState<string | undefined>(undefined);

  // 5-Step Rollback / Restore Points (persisted in localStorage)
  const [restorePoints, setRestorePoints] = useState<RestorePoint[]>(() => {
    try {
      const raw = localStorage.getItem("attolang_restore_points_v1");
      if (!raw) return [];
      const parsed = JSON.parse(raw);
      return Array.isArray(parsed) ? parsed.slice(0, 5) : [];
    } catch {
      return [];
    }
  });
  const [rollbackOpen, setRollbackOpen] = useState(false);
  const [rollbackNotice, setRollbackNotice] = useState<string | null>(null);
  const rollbackMenuRef = React.useRef<HTMLDivElement>(null);

  useEffect(() => {
    if (!rollbackOpen) return;
    const onPointerDown = (e: MouseEvent) => {
      if (rollbackMenuRef.current && !rollbackMenuRef.current.contains(e.target as Node)) {
        setRollbackOpen(false);
      }
    };
    const onKeyDown = (e: KeyboardEvent) => {
      if (e.key === "Escape") setRollbackOpen(false);
    };
    document.addEventListener("mousedown", onPointerDown);
    document.addEventListener("keydown", onKeyDown);
    return () => {
      document.removeEventListener("mousedown", onPointerDown);
      document.removeEventListener("keydown", onKeyDown);
    };
  }, [rollbackOpen]);

  useEffect(() => {
    try {
      localStorage.setItem("attolang_restore_points_v1", JSON.stringify(restorePoints.slice(0, 5)));
    } catch {
      // ignore storage quota errors
    }
  }, [restorePoints]);

  const saveRestorePoint = useCallback((codeSnap: string, fileSnap: string, label: string) => {
    setRestorePoints((prev) => {
      if (prev.length > 0 && prev[0].code === codeSnap && prev[0].filename === fileSnap) {
        return prev;
      }
      const next: RestorePoint = {
        id: Date.now() + Math.floor(Math.random() * 1000),
        label,
        filename: fileSnap,
        code: codeSnap,
        savedAt: new Date().toLocaleTimeString(),
      };
      return [next, ...prev].slice(0, 5);
    });
  }, []);

  const flashNotice = (msg: string) => {
    setRollbackNotice(msg);
    setTimeout(() => setRollbackNotice(null), 2600);
  };

  useEffect(() => {
    document.documentElement.classList.toggle("dark", dark);
  }, [dark]);

  const runCompiler = useCallback(
    async (override?: {
      src?: string;
      file?: string;
      cmd?: AttocCommand;
      opt?: 0 | 1 | 2;
      switchToInspector?: InspectorTab;
      skipBackup?: boolean;
    }) => {
      const targetSrc = override?.src ?? source;
      const targetFile = override?.file ?? filename;
      const targetCmd = override?.cmd ?? command;
      const targetOpt = override?.opt ?? optLevel;

      if (!override?.skipBackup) {
        saveRestorePoint(targetSrc, targetFile, `Before attoc ${targetCmd}`);
      }

      setCompiling(true);
      setApiError(null);
      const controller = new AbortController();
      const timeoutId = window.setTimeout(() => controller.abort(), 12000);
      try {
        const res = await fetch("/api/attoc/compile", {
          method: "POST",
          headers: { "Content-Type": "application/json" },
          signal: controller.signal,
          body: JSON.stringify({
            source: targetSrc,
            filename: targetFile,
            command: targetCmd,
            optLevel: targetOpt,
            breakpoints: Array.from(breakpoints),
            includeTokens: true,
            includeAst: true,
          }),
        });
        const data: CompileResult = await res.json();
        if (!res.ok && !data.diagnostics) {
          setApiError(data.error || "Compiler endpoint returned an error.");
        } else {
          setResult(data);
          if (targetCmd === "debug" && data.trace && data.trace.length > 0) {
            setDebugFrameIndex(0);
          }
          if (override?.switchToInspector) {
            setInspectorTab(override.switchToInspector);
          } else if (!data.ok && data.errorCount > 0) {
            setInspectorTab("diagnostics");
          } else if (targetCmd === "emit-ir" || targetCmd === "compile") {
            setInspectorTab("llvm");
          } else if (targetCmd === "optimize") {
            setInspectorTab("optimizer");
          }
        }
      } catch (err: unknown) {
        if (err instanceof DOMException && err.name === "AbortError") {
          setApiError("Compiler request timed out after 12 seconds. Please try again.");
        } else {
          setApiError("Unable to reach the attoc compiler server.");
        }
      } finally {
        window.clearTimeout(timeoutId);
        setCompiling(false);
      }
    },
    [source, filename, command, optLevel, breakpoints, saveRestorePoint]
  );

  const runTests = useCallback(async () => {
    setTesting(true);
    try {
      const res = await fetch("/api/tests/run", { method: "POST" });
      const data: TestSuiteResult = await res.json();
      setTestSuite(data);
    } catch {
      // ignore transient
    } finally {
      setTesting(false);
    }
  }, []);

  useEffect(() => {
    fetch("/api/environment")
      .then((r) => r.json())
      .then(setEnv)
      .catch(() => null);

    fetch("/api/examples")
      .then((r) => r.json())
      .then((d) => {
        const list: ExampleFile[] = d.examples || [];
        setExamples(list);
        if (list.length > 0) {
          const hello = list.find((e) => e.name === "hello.atto") || list[0];
          setFilename(hello.name);
          setSource(hello.content);
          void runCompiler({ src: hello.content, file: hello.name, cmd: "run", opt: 1, switchToInspector: "output", skipBackup: true });
        } else {
          void runCompiler({ src: DEFAULT_FALLBACK_CODE, file: "hello.atto", cmd: "run", opt: 1, switchToInspector: "output", skipBackup: true });
        }
      })
      .catch(() => {
        void runCompiler({ src: DEFAULT_FALLBACK_CODE, file: "hello.atto", cmd: "run", opt: 1, switchToInspector: "output", skipBackup: true });
      });

    void runTests();
    // eslint-disable-next-line react-hooks/exhaustive-deps
  }, []);

  const toggleBreakpoint = (line: number) => {
    setBreakpoints((prev) => {
      const next = new Set(prev);
      if (next.has(line)) next.delete(line);
      else next.add(line);
      return next;
    });
  };

  const handleSelectExample = (name: string) => {
    const ex = examples.find((e) => e.name === name);
    if (!ex) return;
    saveRestorePoint(source, filename, `Before switching to ${name}`);
    setFilename(ex.name);
    setSource(ex.content);
    setHighlightLine(null);
    const nextCmd: AttocCommand =
      ex.name === "diagnostics_demo.atto"
        ? "check"
        : ex.name === "optimizer_demo.atto"
        ? "optimize"
        : "run";
    setCommand(nextCmd);
    void runCompiler({
      src: ex.content,
      file: ex.name,
      cmd: nextCmd,
      opt: ex.name === "optimizer_demo.atto" ? 2 : optLevel,
      switchToInspector:
        ex.name === "diagnostics_demo.atto"
          ? "diagnostics"
          : ex.name === "optimizer_demo.atto"
          ? "optimizer"
          : "output",
    });
    if (ex.name === "optimizer_demo.atto") setOptLevel(2);
  };

  const handleCopyText = async (text: string) => {
    try {
      await navigator.clipboard.writeText(text);
      setCopiedIr(true);
      setTimeout(() => setCopiedIr(false), 1500);
    } catch {
      // ignore clipboard denial
    }
  };

  const handleDownload = (name: string, content: string) => {
    const blob = new Blob([content], { type: "text/plain;charset=utf-8" });
    const url = URL.createObjectURL(blob);
    const a = document.createElement("a");
    a.href = url;
    a.download = name;
    document.body.appendChild(a);
    a.click();
    a.remove();
    URL.revokeObjectURL(url);
  };

  const handleDownloadLog = () => {
    const logText = buildTroubleshootLog({
      filename,
      source,
      command,
      optLevel,
      result,
      env,
      restorePoints,
      apiError,
    });
    const stamp = new Date().toISOString().replace(/[:.]/g, "-").slice(0, 19);
    handleDownload(`attolang-troubleshoot-${stamp}.txt`, logText);
    flashNotice("Notepad troubleshooting log (.txt) downloaded.");
  };

  const handleSaveManualRestorePoint = () => {
    saveRestorePoint(source, filename, "Manual restore point");
    flashNotice(`Restore point saved (${Math.min(5, restorePoints.length + 1)}/5).`);
  };

  const handleRestorePoint = (rp: RestorePoint) => {
    setFilename(rp.filename);
    setSource(rp.code);
    setHighlightLine(null);
    setRollbackOpen(false);
    flashNotice(`Restored "${rp.label}" (${rp.savedAt}).`);
    void runCompiler({
      src: rp.code,
      file: rp.filename,
      cmd: "check",
      switchToInspector: "output",
      skipBackup: true,
    });
  };

  const handleStepBackOne = () => {
    if (restorePoints.length === 0) return;
    handleRestorePoint(restorePoints[0]);
    setRestorePoints((prev) => prev.slice(1));
  };

  const navItems: Array<{ id: ViewId; label: string }> = [
    { id: "workbench", label: "Workbench" },
    { id: "debugger", label: "Debugger" },
    { id: "tests", label: "Tests" },
    { id: "repository", label: "Repository" },
    { id: "docs", label: "Documentation" },
  ];

  const inspectorTabs: Array<{ id: InspectorTab; label: string }> = [
    { id: "output", label: "Output" },
    {
      id: "diagnostics",
      label:
        result && result.diagnostics.length > 0
          ? `Diagnostics (${result.diagnostics.length})`
          : "Diagnostics",
    },
    { id: "llvm", label: "LLVM IR" },
    { id: "attoir", label: "AttoIR" },
    { id: "optimizer", label: "Optimizer" },
    { id: "ast", label: "AST" },
    { id: "tokens", label: "Tokens" },
    { id: "symbols", label: "Symbols" },
    { id: "ai", label: "AI Assistant" },
  ];

  const optBefore = result?.optStats?.instructionsBefore ?? 0;
  const optAfter = result?.optStats?.instructionsAfter ?? 0;
  const optPct = optBefore > 0 ? Math.max(0, Math.round(((optBefore - optAfter) / optBefore) * 100)) : 0;

  return (
    <div className="min-h-screen flex flex-col bg-[#f8f9fb] dark:bg-[#0b1019] text-slate-900 dark:text-slate-100">
      {/* Top Bar Contract: 3 zones separated by gap-8 */}
      <header className="sticky top-0 z-50 h-14 px-6 bg-white/95 dark:bg-[#0d1422]/95 backdrop-blur border-b border-slate-200 dark:border-[#232f44] flex items-center justify-between gap-8">
        {/* Zone 1: Single-element Brand Wordmark */}
        <button
          type="button"
          onClick={() => {
            setRollbackOpen(false);
            setView("workbench");
            window.scrollTo({ top: 0, behavior: "smooth" });
          }}
          className="cursor-pointer font-bold text-lg tracking-tight text-red-600 dark:text-red-500 hover:text-red-700 dark:hover:text-red-400 transition-colors whitespace-nowrap shrink-0 h-full flex items-center"
          style={{ fontFamily: "var(--font-display)" }}
        >
          Atto-Lang
        </button>

        {/* Zone 2: 5 clean single-line navigation links */}
        <nav className="hidden md:flex items-center gap-6 text-[13px] font-medium h-full">
          {navItems.map((item) => {
            const active = view === item.id;
            return (
              <button
                key={item.id}
                type="button"
                onClick={() => {
                  setRollbackOpen(false);
                  setView(item.id);
                  window.scrollTo({ top: 0, behavior: "smooth" });
                  if (item.id === "debugger" && (!result?.trace || result.trace.length === 0)) {
                    void runCompiler({ cmd: "debug", skipBackup: true });
                  }
                  if (item.id === "tests" && !testSuite) {
                    void runTests();
                  }
                }}
                className={`cursor-pointer h-full px-1 inline-flex items-center border-b-2 transition-colors whitespace-nowrap shrink-0 ${
                  active
                    ? "border-blue-700 dark:border-blue-500 text-slate-900 dark:text-slate-50"
                    : "border-transparent text-slate-600 dark:text-slate-400 hover:text-slate-900 dark:hover:text-slate-200"
                }`}
              >
                {item.label}
              </button>
            );
          })}
        </nav>

        {/* Zone 3: 1 primary action */}
        <div className="flex items-center shrink-0">
          <button
            type="button"
            onClick={() => {
              setRollbackOpen(false);
              setView("workbench");
              void runCompiler({ cmd: command });
            }}
            disabled={compiling}
            className="cursor-pointer inline-flex items-center gap-2 px-4 py-2 text-[13px] font-medium rounded-md bg-blue-700 hover:bg-blue-800 dark:bg-blue-600 dark:hover:bg-blue-500 disabled:opacity-60 disabled:cursor-not-allowed text-white transition-colors whitespace-nowrap shrink-0"
          >
            {compiling ? <Loader2 className="w-3.5 h-3.5 animate-spin" /> : <Play className="w-3.5 h-3.5" />}
            {compiling ? "Compiling..." : "Run attoc"}
          </button>
        </div>
      </header>

      {/* Mobile Nav */}
      <div className="flex md:hidden items-center gap-1 overflow-x-auto px-4 py-2 bg-white dark:bg-[#0d1422] border-b border-slate-200 dark:border-[#232f44]">
        {navItems.map((item) => (
          <button
            key={item.id}
            type="button"
            onClick={() => setView(item.id)}
            className={`px-3 py-1.5 text-[12px] font-medium rounded-md whitespace-nowrap shrink-0 ${
              view === item.id
                ? "bg-blue-700 text-white"
                : "text-slate-600 dark:text-slate-400"
            }`}
          >
            {item.label}
          </button>
        ))}
      </div>

      {/* Main Content */}
      <main className="flex-1 w-full max-w-[1440px] mx-auto px-4 md:px-6 py-5">
        {view === "workbench" && (
          <div className="space-y-4">
            {/* Workspace Control Strip (below header per Top Bar Contract) */}
            <div className="flex flex-wrap items-center justify-between gap-3 pb-4 border-b border-slate-200 dark:border-[#232f44]">
              <div className="flex flex-wrap items-center gap-3">
                {/* Example Picker */}
                <label className="flex items-center gap-2 text-[12px] font-medium text-slate-600 dark:text-slate-400">
                  <span className="whitespace-nowrap">Example</span>
                  <select
                    value={filename}
                    onChange={(e) => handleSelectExample(e.target.value)}
                    className="px-2.5 py-1.5 text-[13px] font-mono rounded-md border border-slate-200 dark:border-[#232f44] bg-white dark:bg-[#111827] text-slate-900 dark:text-slate-100 focus:outline-none focus:ring-2 focus:ring-blue-600/30"
                  >
                    {examples.map((ex) => (
                      <option key={ex.name} value={ex.name}>
                        {ex.name}
                      </option>
                    ))}
                  </select>
                </label>

                {/* CLI Command Picker */}
                <label className="flex items-center gap-2 text-[12px] font-medium text-slate-600 dark:text-slate-400">
                  <span className="whitespace-nowrap">Command</span>
                  <select
                    value={command}
                    onChange={(e) => setCommand(e.target.value as AttocCommand)}
                    className="px-2.5 py-1.5 text-[13px] font-mono rounded-md border border-slate-200 dark:border-[#232f44] bg-white dark:bg-[#111827] text-slate-900 dark:text-slate-100 focus:outline-none focus:ring-2 focus:ring-blue-600/30"
                  >
                    {COMMAND_OPTIONS.map((opt) => (
                      <option key={opt.id} value={opt.id}>
                        attoc {opt.label}
                      </option>
                    ))}
                  </select>
                </label>

                {/* Optimization level segmented control */}
                <div className="flex items-center gap-0.5 p-0.5 rounded-md bg-slate-200/70 dark:bg-[#182132]" role="group" aria-label="Optimization level">
                  {([0, 1, 2] as const).map((lvl) => (
                    <button
                      key={lvl}
                      type="button"
                      onClick={() => {
                        setOptLevel(lvl);
                        void runCompiler({ opt: lvl });
                      }}
                      className={`px-2.5 py-1 text-[12px] font-mono font-medium rounded transition-colors whitespace-nowrap shrink-0 ${
                        optLevel === lvl
                          ? "bg-white dark:bg-[#0b1019] text-slate-900 dark:text-slate-100 shadow-sm"
                          : "text-slate-600 dark:text-slate-400 hover:text-slate-900 dark:hover:text-slate-200"
                      }`}
                    >
                      -O{lvl}
                    </button>
                  ))}
                </div>
              </div>

              {/* Right utility controls: 5-step Rollback, Notepad Log, Save .atto, Theme */}
              <div className="flex flex-wrap items-center gap-2 relative">
                <button
                  type="button"
                  onClick={handleSaveManualRestorePoint}
                  title="Save a manual restore point (keeps last 5)"
                  className="inline-flex items-center gap-1.5 px-2.5 py-1.5 text-[12px] font-medium rounded-md border border-slate-200 dark:border-[#232f44] bg-white dark:bg-[#111827] text-slate-700 dark:text-slate-200 hover:bg-slate-50 dark:hover:bg-slate-800 whitespace-nowrap shrink-0"
                >
                  <Save className="w-3.5 h-3.5" />
                  Save Point
                </button>
                <button
                  type="button"
                  onClick={handleStepBackOne}
                  disabled={restorePoints.length === 0}
                  title="Quick rollback 1 step back"
                  className="inline-flex items-center gap-1 px-2.5 py-1.5 text-[12px] font-medium rounded-md border border-slate-200 dark:border-[#232f44] bg-white dark:bg-[#111827] text-slate-700 dark:text-slate-200 hover:bg-slate-50 dark:hover:bg-slate-800 disabled:opacity-40 whitespace-nowrap shrink-0"
                >
                  <Undo2 className="w-3.5 h-3.5" />
                  Undo
                </button>
                <div className="relative" ref={rollbackMenuRef}>
                  <button
                    type="button"
                    onClick={() => setRollbackOpen((o) => !o)}
                    className="inline-flex items-center gap-1.5 px-2.5 py-1.5 text-[12px] font-medium rounded-md border border-slate-200 dark:border-[#232f44] bg-white dark:bg-[#111827] text-slate-700 dark:text-slate-200 hover:bg-slate-50 dark:hover:bg-slate-800 whitespace-nowrap shrink-0 tabular-nums"
                  >
                    <History className="w-3.5 h-3.5" />
                    Rollback ({restorePoints.length}/5)
                  </button>
                  {rollbackOpen && (
                    <div className="absolute right-0 mt-2 w-80 z-40 rounded-lg border border-slate-200 dark:border-[#232f44] bg-white dark:bg-[#111827] shadow-lg overflow-hidden">
                      <div className="px-3.5 py-2.5 border-b border-slate-200 dark:border-[#232f44] flex items-center justify-between text-[12px]">
                        <span className="font-semibold text-slate-900 dark:text-slate-100">
                          5-Step Restore Points
                        </span>
                        <button
                          type="button"
                          onClick={() => setRollbackOpen(false)}
                          className="text-slate-500 hover:text-slate-900 dark:hover:text-slate-100"
                        >
                          Close
                        </button>
                      </div>
                      {restorePoints.length === 0 ? (
                        <div className="p-4 text-[12px] text-slate-500 dark:text-slate-400">
                          No restore points yet. Click <strong>Save Point</strong> or run <code className="font-mono">attoc</code> to capture snapshots.
                        </div>
                      ) : (
                        <div className="divide-y divide-slate-100 dark:divide-[#1e293b] max-h-72 overflow-auto atto-scroll">
                          {restorePoints.map((rp, idx) => (
                            <div key={rp.id} className="p-3 hover:bg-slate-50 dark:hover:bg-slate-800/40 space-y-1.5">
                              <div className="flex items-center justify-between gap-2 text-[12px]">
                                <span className="font-medium text-slate-900 dark:text-slate-100 truncate">
                                  Step -{idx + 1}: {rp.label}
                                </span>
                                <span className="text-slate-400 tabular-nums shrink-0">{rp.savedAt}</span>
                              </div>
                              <div className="text-[11px] font-mono text-slate-500 dark:text-slate-400 truncate">
                                {rp.filename} · {rp.code.split("\n").length} lines
                              </div>
                              <div className="flex justify-end">
                                <button
                                  type="button"
                                  onClick={() => handleRestorePoint(rp)}
                                  className="px-2.5 py-1 text-[11px] font-medium rounded border border-blue-700 text-blue-700 hover:bg-blue-50 dark:border-blue-500 dark:text-blue-400 dark:hover:bg-blue-950/50"
                                >
                                  Restore this point
                                </button>
                              </div>
                            </div>
                          ))}
                        </div>
                      )}
                    </div>
                  )}
                </div>
                <button
                  type="button"
                  onClick={handleDownloadLog}
                  title="Download troubleshooting log as Windows Notepad .txt file"
                  className="inline-flex items-center gap-1.5 px-2.5 py-1.5 text-[12px] font-medium rounded-md border border-slate-200 dark:border-[#232f44] bg-white dark:bg-[#111827] text-slate-700 dark:text-slate-200 hover:bg-slate-50 dark:hover:bg-slate-800 whitespace-nowrap shrink-0"
                >
                  <FileText className="w-3.5 h-3.5" />
                  Log (.txt)
                </button>
                <button
                  type="button"
                  onClick={() => handleDownload(filename, source)}
                  className="inline-flex items-center gap-1.5 px-2.5 py-1.5 text-[12px] font-medium rounded-md border border-slate-200 dark:border-[#232f44] bg-white dark:bg-[#111827] text-slate-700 dark:text-slate-200 hover:bg-slate-50 dark:hover:bg-slate-800 whitespace-nowrap shrink-0"
                >
                  <Download className="w-3.5 h-3.5" />
                  Save .atto
                </button>
                <button
                  type="button"
                  onClick={() => setDark((d) => !d)}
                  aria-label="Toggle light or dark theme"
                  className="inline-flex items-center justify-center w-8 h-8 rounded-md border border-slate-200 dark:border-[#232f44] bg-white dark:bg-[#111827] text-slate-700 dark:text-slate-200 hover:bg-slate-50 dark:hover:bg-slate-800 shrink-0"
                >
                  {dark ? <Sun className="w-4 h-4" /> : <Moon className="w-4 h-4" />}
                </button>
              </div>
            </div>

            {rollbackNotice && (
              <div className="flex items-center gap-2 px-4 py-2 rounded-md border border-blue-200 dark:border-blue-900/60 bg-blue-50/70 dark:bg-blue-950/30 text-[12px] font-medium text-blue-800 dark:text-blue-300">
                <CheckCircle2 className="w-3.5 h-3.5 shrink-0" />
                <span>{rollbackNotice}</span>
              </div>
            )}

            {apiError && (
              <div className="flex items-center gap-2.5 px-4 py-3 rounded-lg border border-red-200 dark:border-red-900/60 bg-red-50/70 dark:bg-red-950/30 text-[13px] text-red-800 dark:text-red-300">
                <AlertCircle className="w-4 h-4 shrink-0" />
                <span>{apiError}</span>
              </div>
            )}

            {/* Split Workbench Grid */}
            <div className="grid grid-cols-1 lg:grid-cols-2 gap-5 items-stretch">
              {/* Left: Source Editor */}
              <div className="h-[600px]">
                <CodeEditor
                  value={source}
                  onChange={setSource}
                  diagnostics={result?.diagnostics}
                  breakpoints={breakpoints}
                  onToggleBreakpoint={toggleBreakpoint}
                  highlightLine={highlightLine}
                />
              </div>

              {/* Right: Compiler Stage Inspector */}
              <div className="h-[600px] flex flex-col bg-white dark:bg-[#111827] border border-slate-200 dark:border-[#232f44] rounded-lg overflow-hidden">
                {/* Tabs */}
                <div className="flex items-center gap-0.5 px-2 pt-2 border-b border-slate-200 dark:border-[#232f44] overflow-x-auto atto-scroll bg-slate-50/70 dark:bg-[#0d1422]">
                  {inspectorTabs.map((t) => {
                    const active = inspectorTab === t.id;
                    return (
                      <button
                        key={t.id}
                        type="button"
                        onClick={() => setInspectorTab(t.id)}
                        className={`px-3 py-2 text-[12px] font-medium border-b-2 transition-colors whitespace-nowrap shrink-0 ${
                          active
                            ? "border-blue-700 dark:border-blue-500 text-slate-900 dark:text-slate-100 bg-white dark:bg-[#111827] rounded-t-md"
                            : "border-transparent text-slate-600 dark:text-slate-400 hover:text-slate-900 dark:hover:text-slate-200"
                        }`}
                      >
                        {t.label}
                      </button>
                    );
                  })}
                </div>

                {/* Tab Body */}
                <div className="flex-1 min-h-0 overflow-hidden">
                  {inspectorTab === "output" && (
                    <div className="h-full flex flex-col overflow-auto atto-scroll p-4 gap-4">
                      {!result ? (
                        <div className="text-[13px] text-slate-500 dark:text-slate-400">
                          Click <strong>Run attoc</strong> to compile and inspect your program.
                        </div>
                      ) : (
                        <>
                          {/* Real Execution Status Line */}
                          <div className="flex flex-wrap items-center justify-between gap-2 pb-3 border-b border-slate-100 dark:border-[#1e293b]">
                            <div className="inline-flex items-center gap-2 text-[13px] font-semibold">
                              {result.ok ? (
                                <>
                                  <CheckCircle2 className="w-4 h-4 text-emerald-600 dark:text-emerald-400" />
                                  <span className="text-emerald-700 dark:text-emerald-400">
                                    Compilation succeeded
                                  </span>
                                </>
                              ) : (
                                <>
                                  <AlertCircle className="w-4 h-4 text-red-600 dark:text-red-400" />
                                  <span className="text-red-700 dark:text-red-400">
                                    Compilation failed ({result.errorCount} error{result.errorCount === 1 ? "" : "s"})
                                  </span>
                                </>
                              )}
                            </div>
                            <div className="text-[12px] text-slate-500 dark:text-slate-400 tabular-nums">
                              attoc {result.command} · -O{result.optLevel} · {result.durationMs.toFixed(2)} ms
                            </div>
                          </div>

                          {/* Native Build Summary when command === build */}
                          {result.command === "build" && result.buildMessage && (
                            <div className="p-3.5 rounded-md border border-slate-200 dark:border-[#232f44] bg-slate-50 dark:bg-[#0d1422] space-y-1.5 text-[13px]">
                              <div className="font-semibold text-slate-900 dark:text-slate-100">
                                Native x86-64 Build Output
                              </div>
                              <div className="font-mono text-[12px] text-slate-700 dark:text-slate-300">
                                {result.buildMessage}
                              </div>
                              {result.nativeRunSizeBytes ? (
                                <div className="text-[12px] text-slate-500 dark:text-slate-400 tabular-nums">
                                  Binary size: {(result.nativeRunSizeBytes / 1024).toFixed(1)} KB · Exit code: {result.nativeRunExitCode}
                                </div>
                              ) : null}
                            </div>
                          )}

                          {/* Stdout terminal */}
                          <div className="flex-1 min-h-[200px] bg-slate-950 text-slate-100 rounded-md p-4 font-mono text-[13px] leading-6 overflow-auto atto-scroll">
                            <pre className="whitespace-pre-wrap">
                              {result.ok
                                ? result.command === "build" && result.nativeRunStdout !== undefined
                                  ? result.nativeRunStdout || "(native binary exited with no output)"
                                  : result.stdout ||
                                    (result.command === "check"
                                      ? `OK: ${result.file} passed lexing, parsing, semantic analysis, and type checking.`
                                      : result.command === "optimize"
                                      ? `Optimizer (-O${result.optLevel}) reduced ${result.optStats.instructionsBefore} -> ${result.optStats.instructionsAfter} AttoIR instructions.`
                                      : result.command === "emit-ir" || result.command === "compile"
                                      ? `Generated ${result.llvmIr.length} bytes of LLVM IR (.ll). Open the LLVM IR tab to inspect.`
                                      : "(program exited with no stdout)")
                                : result.diagnostics
                                    .map((d) => `[${d.code}] ${d.severity.toUpperCase()} (${d.line}:${d.column}): ${d.message}`)
                                    .join("\n")}
                            </pre>
                          </div>

                          {/* Quiet metrics row */}
                          <div className="flex flex-wrap items-center gap-x-4 gap-y-1 text-[12px] text-slate-500 dark:text-slate-400 tabular-nums">
                            <span>Exit code: {result.exitCode}</span>
                            <span aria-hidden="true">·</span>
                            <span>Warnings: {result.warningCount}</span>
                            <span aria-hidden="true">·</span>
                            <span>IR instructions: {result.optStats.instructionsAfter}</span>
                            {result.stepsExecuted > 0 && (
                              <>
                                <span aria-hidden="true">·</span>
                                <span>VM steps: {result.stepsExecuted}</span>
                              </>
                            )}
                          </div>
                        </>
                      )}
                    </div>
                  )}

                  {inspectorTab === "diagnostics" && (
                    <div className="h-full overflow-auto atto-scroll p-4 space-y-3">
                      {!result || result.diagnostics.length === 0 ? (
                        <div className="p-6 text-center space-y-1.5">
                          <CheckCircle2 className="w-6 h-6 text-emerald-600 dark:text-emerald-400 mx-auto" />
                          <p className="text-[14px] font-medium text-slate-900 dark:text-slate-100">
                            No errors or warnings
                          </p>
                          <p className="text-[13px] text-slate-500 dark:text-slate-400">
                            Try selecting <code className="font-mono text-xs">diagnostics_demo.atto</code> to inspect structured compiler diagnostics.
                          </p>
                        </div>
                      ) : (
                        result.diagnostics.map((d, idx) => (
                          <div
                            key={`${d.code}-${idx}`}
                            className="p-4 rounded-md border border-slate-200 dark:border-[#232f44] bg-slate-50/50 dark:bg-[#0d1422] space-y-2.5"
                          >
                            <div className="flex flex-wrap items-center justify-between gap-2">
                              <button
                                type="button"
                                onClick={() => setHighlightLine(d.line)}
                                className="inline-flex items-center gap-2 text-[13px] font-semibold text-left"
                              >
                                {d.severity === "error" ? (
                                  <AlertCircle className="w-4 h-4 text-red-600 dark:text-red-400 shrink-0" />
                                ) : (
                                  <AlertTriangle className="w-4 h-4 text-amber-600 dark:text-amber-400 shrink-0" />
                                )}
                                <span
                                  className={
                                    d.severity === "error"
                                      ? "text-red-700 dark:text-red-400"
                                      : "text-amber-700 dark:text-amber-400"
                                  }
                                >
                                  {d.severity === "error" ? "Error" : "Warning"} {d.code}
                                </span>
                                <span className="text-slate-400 font-normal">· {d.stage}</span>
                              </button>
                              <span className="font-mono text-[12px] text-slate-500 dark:text-slate-400 tabular-nums">
                                {d.file}:{d.line}:{d.column}
                              </span>
                            </div>

                            <p className="text-[13px] text-slate-900 dark:text-slate-100">{d.message}</p>

                            {d.sourceLine && (
                              <pre className="p-2.5 rounded bg-slate-950 text-slate-100 font-mono text-[12px] leading-5 overflow-x-auto">
{`${d.line} | ${d.sourceLine}
${" ".repeat(String(d.line).length)} | ${" ".repeat(Math.max(0, d.column - 1))}^`}
                              </pre>
                            )}

                            {d.suggestion && (
                              <p className="text-[12px] text-slate-600 dark:text-slate-400">
                                <strong className="text-slate-800 dark:text-slate-200">Suggestion:</strong>{" "}
                                {d.suggestion}
                              </p>
                            )}

                            <div className="pt-1 flex items-center gap-3">
                              <button
                                type="button"
                                onClick={() => setHighlightLine(d.line)}
                                className="text-[12px] font-medium text-blue-700 dark:text-blue-400 hover:underline"
                              >
                                Locate line {d.line}
                              </button>
                              <button
                                type="button"
                                onClick={() => {
                                  setAiPresetTask("explain_errors");
                                  setInspectorTab("ai");
                                }}
                                className="text-[12px] font-medium text-slate-600 dark:text-slate-400 hover:text-slate-900 dark:hover:text-slate-200 hover:underline"
                              >
                                Explain with AI
                              </button>
                            </div>
                          </div>
                        ))
                      )}
                    </div>
                  )}

                  {inspectorTab === "llvm" && (
                    <div className="h-full flex flex-col">
                      <div className="px-4 py-2 border-b border-slate-200 dark:border-[#232f44] flex items-center justify-between gap-2 text-[12px]">
                        <span className="text-slate-500 dark:text-slate-400">
                          {result?.llvmApiLinked ? "LLVM C++ API PassBuilder" : "Built-in LLVM IR (.ll) Emitter"} · -O{result?.optLevel ?? optLevel}
                        </span>
                        <div className="flex items-center gap-2">
                          <button
                            type="button"
                            onClick={() => handleCopyText(result?.llvmIr ?? "")}
                            disabled={!result?.llvmIr}
                            className="inline-flex items-center gap-1 text-slate-600 dark:text-slate-300 hover:text-blue-700 dark:hover:text-blue-400 disabled:opacity-40"
                          >
                            {copiedIr ? <Check className="w-3.5 h-3.5" /> : <Copy className="w-3.5 h-3.5" />}
                            {copiedIr ? "Copied" : "Copy"}
                          </button>
                          <button
                            type="button"
                            onClick={() =>
                              handleDownload(filename.replace(/\.atto$/, ".ll"), result?.llvmIr ?? "")
                            }
                            disabled={!result?.llvmIr}
                            className="inline-flex items-center gap-1 text-slate-600 dark:text-slate-300 hover:text-blue-700 dark:hover:text-blue-400 disabled:opacity-40"
                          >
                            <Download className="w-3.5 h-3.5" />
                            .ll
                          </button>
                        </div>
                      </div>
                      <pre className="flex-1 p-4 overflow-auto atto-scroll font-mono text-[12px] leading-5 bg-slate-950 text-slate-100">
                        {result?.llvmIr || "Fix compilation errors to generate LLVM IR."}
                      </pre>
                    </div>
                  )}

                  {inspectorTab === "attoir" && (
                    <div className="h-full flex flex-col">
                      <div className="px-4 py-2 border-b border-slate-200 dark:border-[#232f44] flex items-center justify-between gap-2">
                        <span className="text-[12px] text-slate-500 dark:text-slate-400">
                          Three-Address Intermediate Representation
                        </span>
                        <div className="flex items-center gap-0.5 p-0.5 rounded bg-slate-100 dark:bg-[#182132]">
                          <button
                            type="button"
                            onClick={() => setIrMode("raw")}
                            className={`px-2.5 py-0.5 text-[11px] font-medium rounded ${
                              irMode === "raw"
                                ? "bg-white dark:bg-[#0b1019] text-slate-900 dark:text-slate-100"
                                : "text-slate-600 dark:text-slate-400"
                            }`}
                          >
                            Unoptimized
                          </button>
                          <button
                            type="button"
                            onClick={() => setIrMode("opt")}
                            className={`px-2.5 py-0.5 text-[11px] font-medium rounded ${
                              irMode === "opt"
                                ? "bg-white dark:bg-[#0b1019] text-slate-900 dark:text-slate-100"
                                : "text-slate-600 dark:text-slate-400"
                            }`}
                          >
                            Optimized (-O{result?.optLevel ?? optLevel})
                          </button>
                        </div>
                      </div>
                      <pre className="flex-1 p-4 overflow-auto atto-scroll font-mono text-[12px] leading-5 bg-slate-950 text-slate-100">
                        {(irMode === "raw" ? result?.attoIrRaw : result?.attoIrOpt) ||
                          "Fix compilation errors to generate AttoIR."}
                      </pre>
                    </div>
                  )}

                  {inspectorTab === "optimizer" && (
                    <div className="h-full overflow-auto atto-scroll p-5 space-y-6">
                      <div className="space-y-1">
                        <h3 className="text-sm font-semibold text-slate-900 dark:text-slate-100">
                          IR Optimization Pass Summary (-O{result?.optStats.level ?? optLevel})
                        </h3>
                        <p className="text-[13px] text-slate-600 dark:text-slate-400">
                          Measures real AttoIR instruction reduction from constant folding, copy propagation, algebraic simplification, and dead code elimination.
                        </p>
                      </div>

                      {result && optBefore > 0 ? (
                        <>
                          <div className="space-y-3 tabular-nums">
                            <div>
                              <div className="flex justify-between text-[12px] mb-1">
                                <span className="text-slate-600 dark:text-slate-400">Before optimization</span>
                                <span className="font-mono font-medium text-slate-900 dark:text-slate-100">{optBefore} instructions</span>
                              </div>
                              <div className="h-3 rounded bg-slate-100 dark:bg-slate-800 overflow-hidden">
                                <div className="h-full bg-slate-400 dark:bg-slate-600 rounded" style={{ width: "100%" }} />
                              </div>
                            </div>
                            <div>
                              <div className="flex justify-between text-[12px] mb-1">
                                <span className="text-slate-600 dark:text-slate-400">After -O{result.optStats.level}</span>
                                <span className="font-mono font-medium text-blue-700 dark:text-blue-400">
                                  {optAfter} instructions ({optPct}% reduction)
                                </span>
                              </div>
                              <div className="h-3 rounded bg-slate-100 dark:bg-slate-800 overflow-hidden">
                                <div
                                  className="h-full bg-blue-700 dark:bg-blue-500 rounded transition-all"
                                  style={{ width: `${Math.max(4, Math.round((optAfter / optBefore) * 100))}%` }}
                                />
                              </div>
                            </div>
                          </div>

                          <table className="w-full text-left border-collapse text-[13px] border-t border-slate-200 dark:border-[#232f44]">
                            <tbody className="divide-y divide-slate-100 dark:divide-[#1e293b]">
                              <tr>
                                <td className="py-2.5 text-slate-600 dark:text-slate-400">Constants folded</td>
                                <td className="py-2.5 font-mono text-right tabular-nums text-slate-900 dark:text-slate-100">
                                  {result.optStats.constantsFolded}
                                </td>
                              </tr>
                              <tr>
                                <td className="py-2.5 text-slate-600 dark:text-slate-400">Algebraic simplifications (x*1, x+0, x*0)</td>
                                <td className="py-2.5 font-mono text-right tabular-nums text-slate-900 dark:text-slate-100">
                                  {result.optStats.algebraicSimplifications}
                                </td>
                              </tr>
                              <tr>
                                <td className="py-2.5 text-slate-600 dark:text-slate-400">Constant copies propagated</td>
                                <td className="py-2.5 font-mono text-right tabular-nums text-slate-900 dark:text-slate-100">
                                  {result.optStats.copiesPropagated}
                                </td>
                              </tr>
                              <tr>
                                <td className="py-2.5 text-slate-600 dark:text-slate-400">Dead instructions removed</td>
                                <td className="py-2.5 font-mono text-right tabular-nums text-slate-900 dark:text-slate-100">
                                  {result.optStats.deadCodeRemoved}
                                </td>
                              </tr>
                            </tbody>
                          </table>
                        </>
                      ) : (
                        <p className="text-[13px] text-slate-500 dark:text-slate-400">
                          Compile a valid file (try <code className="font-mono text-xs">optimizer_demo.atto</code>) with -O1 or -O2 to inspect pass metrics.
                        </p>
                      )}
                    </div>
                  )}

                  {inspectorTab === "ast" && <AstTree ast={result?.ast} />}

                  {inspectorTab === "tokens" && (
                    <div className="h-full overflow-auto atto-scroll">
                      <table className="w-full text-left border-collapse">
                        <thead className="sticky top-0 bg-slate-50 dark:bg-[#0d1422] border-b border-slate-200 dark:border-[#232f44] text-[11px] font-medium text-slate-500 dark:text-slate-400">
                          <tr>
                            <th className="px-3 py-2 w-12">#</th>
                            <th className="px-3 py-2 w-32">Kind</th>
                            <th className="px-3 py-2">Lexeme</th>
                            <th className="px-3 py-2 w-20 text-right">Pos</th>
                          </tr>
                        </thead>
                        <tbody className="divide-y divide-slate-100 dark:divide-[#1e293b] font-mono text-[12px]">
                          {(result?.tokens ?? []).map((tk, i) => (
                            <tr key={i} className="hover:bg-slate-50 dark:hover:bg-slate-800/40">
                              <td className="px-3 py-1.5 text-slate-400 tabular-nums">{i + 1}</td>
                              <td className="px-3 py-1.5 text-blue-700 dark:text-blue-400">{tk.kind}</td>
                              <td className="px-3 py-1.5 text-slate-800 dark:text-slate-200 break-all">
                                {tk.lexeme || "—"}
                              </td>
                              <td className="px-3 py-1.5 text-slate-500 text-right tabular-nums">
                                {tk.line}:{tk.column}
                              </td>
                            </tr>
                          ))}
                        </tbody>
                      </table>
                    </div>
                  )}

                  {inspectorTab === "symbols" && (
                    <div className="h-full overflow-auto atto-scroll">
                      {(result?.symbols ?? []).length === 0 ? (
                        <div className="p-6 text-[13px] text-slate-500 dark:text-slate-400">
                          No symbols recorded for the current compilation unit.
                        </div>
                      ) : (
                        <table className="w-full text-left border-collapse">
                          <thead className="sticky top-0 bg-slate-50 dark:bg-[#0d1422] border-b border-slate-200 dark:border-[#232f44] text-[11px] font-medium text-slate-500 dark:text-slate-400">
                            <tr>
                              <th className="px-4 py-2">Scope</th>
                              <th className="px-4 py-2">Symbol</th>
                              <th className="px-4 py-2">Type</th>
                              <th className="px-4 py-2">Kind</th>
                              <th className="px-4 py-2 text-right">Line</th>
                            </tr>
                          </thead>
                          <tbody className="divide-y divide-slate-100 dark:divide-[#1e293b] font-mono text-[12px]">
                            {(result?.symbols ?? []).map((sym, i) => (
                              <tr key={`${sym.scope}-${sym.name}-${i}`}>
                                <td className="px-4 py-2 text-slate-500">{sym.scope}</td>
                                <td className="px-4 py-2 text-slate-900 dark:text-slate-100 font-medium">
                                  {sym.name}
                                </td>
                                <td className="px-4 py-2 text-blue-700 dark:text-blue-400">{sym.type}</td>
                                <td className="px-4 py-2 text-slate-600 dark:text-slate-400">
                                  {sym.const ? "const" : "let/param"}
                                </td>
                                <td className="px-4 py-2 text-slate-500 text-right tabular-nums">
                                  {sym.line}
                                </td>
                              </tr>
                            ))}
                          </tbody>
                        </table>
                      )}
                    </div>
                  )}

                  {inspectorTab === "ai" && (
                    <AiAssistantPanel
                      source={source}
                      diagnostics={result?.diagnostics ?? []}
                      llvmIr={result?.llvmIr ?? ""}
                      aiConfigured={env?.aiConfigured ?? false}
                      presetTask={aiPresetTask}
                      onApplyCode={(newCode) => {
                        setSource(newCode);
                        void runCompiler({ src: newCode, cmd: "run", switchToInspector: "output" });
                      }}
                    />
                  )}
                </div>
              </div>
            </div>
          </div>
        )}

        {view === "debugger" && (
          <DebuggerView
            source={source}
            filename={filename}
            trace={result?.trace ?? []}
            frameIndex={debugFrameIndex}
            setFrameIndex={setDebugFrameIndex}
            breakpoints={breakpoints}
            onToggleBreakpoint={toggleBreakpoint}
            onStartDebug={() => void runCompiler({ cmd: "debug" })}
            loading={compiling}
          />
        )}

        {view === "tests" && (
          <TestsView suite={testSuite} loading={testing} onRunTests={runTests} />
        )}

        {view === "repository" && (
          <RepoView
            onLoadExampleIntoWorkbench={(name, content) => {
              setFilename(name);
              setSource(content);
              setView("workbench");
              void runCompiler({ src: content, file: name, cmd: "run", switchToInspector: "output" });
            }}
          />
        )}

        {view === "docs" && <DocsView env={env} />}
      </main>

      {/* Attribution Footer */}
      <footer className="mt-8 border-t border-slate-200 dark:border-[#232f44] bg-white dark:bg-[#0d1422]">
        <div className="max-w-[1440px] mx-auto px-6 py-4 flex flex-wrap items-center justify-between gap-3 text-[12px] text-slate-500 dark:text-slate-400">
          <div className="space-y-0.5">
            <div className="font-medium text-slate-700 dark:text-slate-300">
              Created &amp; Developed Alex D Mills · An Original AI-Powered Application
            </div>
            <div>
              © 2026 All Rights Reserved. No Unauthorized Copying or Redistribution.
            </div>
          </div>
          <div className="flex items-center gap-3">
            <span>Write Code. Compile Ideas. Build Intelligence.</span>
            <span aria-hidden="true">·</span>
            <a
              href="https://github.com/Arunk9626/Atto-Lang-Intelligence-Compiler"
              target="_blank"
              rel="noreferrer"
              className="hover:text-slate-900 dark:hover:text-slate-200 underline-offset-2 hover:underline"
            >
              GitHub
            </a>
          </div>
        </div>
      </footer>
    </div>
  );
}
