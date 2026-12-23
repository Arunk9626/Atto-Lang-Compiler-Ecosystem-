import React from "react";
import { Play, RotateCcw, SkipBack, SkipForward, ArrowDownToLine } from "lucide-react";
import type { DebugFrame } from "../types";
import { CodeEditor } from "./CodeEditor";

interface DebuggerViewProps {
  source: string;
  filename: string;
  trace: DebugFrame[];
  frameIndex: number;
  setFrameIndex: (idx: number) => void;
  breakpoints: Set<number>;
  onToggleBreakpoint: (line: number) => void;
  onStartDebug: () => void;
  loading: boolean;
}

export const DebuggerView: React.FC<DebuggerViewProps> = ({
  source,
  filename,
  trace,
  frameIndex,
  setFrameIndex,
  breakpoints,
  onToggleBreakpoint,
  onStartDebug,
  loading,
}) => {
  const frame = trace.length > 0 ? trace[Math.min(frameIndex, trace.length - 1)] : null;

  const jumpNextBreakpoint = () => {
    for (let i = frameIndex + 1; i < trace.length; i++) {
      if (breakpoints.has(trace[i].line) || trace[i].event === "breakpoint") {
        setFrameIndex(i);
        return;
      }
    }
    if (trace.length > 0) setFrameIndex(trace.length - 1);
  };

  return (
    <div className="space-y-4">
      {/* Toolbar */}
      <div className="flex flex-wrap items-center justify-between gap-3 pb-4 border-b border-slate-200 dark:border-[#232f44]">
        <div className="flex items-center gap-3 text-[13px] text-slate-600 dark:text-slate-400 tabular-nums">
          <span className="font-semibold text-slate-900 dark:text-slate-100">{filename}</span>
          <span aria-hidden="true">·</span>
          <span>{trace.length > 0 ? `Frame ${frameIndex + 1} of ${trace.length}` : "No trace recorded"}</span>
          <span aria-hidden="true">·</span>
          <span>Click any line number to toggle breakpoint</span>
        </div>

        <div className="flex items-center gap-2">
          <button
            type="button"
            onClick={onStartDebug}
            disabled={loading}
            className="inline-flex items-center gap-1.5 px-3.5 py-2 text-[13px] font-medium rounded-md bg-blue-700 hover:bg-blue-800 disabled:opacity-50 text-white transition-colors whitespace-nowrap shrink-0"
          >
            <Play className="w-3.5 h-3.5" />
            {loading ? "Tracing..." : "Record Debug Trace"}
          </button>
          <button
            type="button"
            onClick={() => setFrameIndex(0)}
            disabled={trace.length === 0 || frameIndex === 0}
            className="inline-flex items-center gap-1.5 px-3 py-2 text-[13px] font-medium rounded-md border border-slate-200 dark:border-[#232f44] bg-white dark:bg-[#111827] text-slate-700 dark:text-slate-200 hover:bg-slate-50 dark:hover:bg-slate-800 disabled:opacity-40 whitespace-nowrap shrink-0"
            title="Restart"
          >
            <RotateCcw className="w-3.5 h-3.5" />
            Restart
          </button>
          <button
            type="button"
            onClick={() => setFrameIndex(Math.max(0, frameIndex - 1))}
            disabled={trace.length === 0 || frameIndex === 0}
            className="inline-flex items-center gap-1 px-2.5 py-2 text-[13px] font-medium rounded-md border border-slate-200 dark:border-[#232f44] bg-white dark:bg-[#111827] text-slate-700 dark:text-slate-200 hover:bg-slate-50 dark:hover:bg-slate-800 disabled:opacity-40 whitespace-nowrap shrink-0"
            title="Step Back"
          >
            <SkipBack className="w-3.5 h-3.5" />
            Back
          </button>
          <button
            type="button"
            onClick={() => setFrameIndex(Math.min(trace.length - 1, frameIndex + 1))}
            disabled={trace.length === 0 || frameIndex >= trace.length - 1}
            className="inline-flex items-center gap-1 px-2.5 py-2 text-[13px] font-medium rounded-md border border-slate-200 dark:border-[#232f44] bg-white dark:bg-[#111827] text-slate-700 dark:text-slate-200 hover:bg-slate-50 dark:hover:bg-slate-800 disabled:opacity-40 whitespace-nowrap shrink-0"
            title="Step Forward"
          >
            <SkipForward className="w-3.5 h-3.5" />
            Step
          </button>
          <button
            type="button"
            onClick={jumpNextBreakpoint}
            disabled={trace.length === 0 || frameIndex >= trace.length - 1}
            className="inline-flex items-center gap-1 px-3 py-2 text-[13px] font-medium rounded-md border border-slate-200 dark:border-[#232f44] bg-white dark:bg-[#111827] text-slate-700 dark:text-slate-200 hover:bg-slate-50 dark:hover:bg-slate-800 disabled:opacity-40 whitespace-nowrap shrink-0"
          >
            <ArrowDownToLine className="w-3.5 h-3.5" />
            Continue
          </button>
        </div>
      </div>

      {/* Main split */}
      <div className="grid grid-cols-1 lg:grid-cols-12 gap-5 items-stretch">
        <div className="lg:col-span-7 h-[560px]">
          <CodeEditor
            value={source}
            readOnly
            breakpoints={breakpoints}
            onToggleBreakpoint={onToggleBreakpoint}
            activeLine={frame?.line ?? null}
          />
        </div>

        <div className="lg:col-span-5 flex flex-col gap-4 min-h-[560px]">
          {!frame ? (
            <div className="flex-1 flex flex-col items-center justify-center p-8 text-center bg-white dark:bg-[#111827] border border-slate-200 dark:border-[#232f44] rounded-lg">
              <h3 className="text-base font-semibold text-slate-900 dark:text-slate-100 mb-1.5">
                Source-Level Step Debugger
              </h3>
              <p className="text-[13px] text-slate-600 dark:text-slate-400 max-w-sm mb-4">
                Record an execution trace via <code className="font-mono text-xs">attoc debug</code> to step through every statement, inspect local variables, and walk the live call stack.
              </p>
              <button
                type="button"
                onClick={onStartDebug}
                className="px-4 py-2 text-[13px] font-medium rounded-md bg-blue-700 hover:bg-blue-800 text-white"
              >
                Record Debug Trace
              </button>
            </div>
          ) : (
            <>
              {/* Active Frame summary */}
              <div className="p-4 bg-white dark:bg-[#111827] border border-slate-200 dark:border-[#232f44] rounded-lg space-y-2">
                <div className="flex items-center justify-between text-[12px] text-slate-500 dark:text-slate-400 tabular-nums">
                  <span className="font-semibold text-slate-900 dark:text-slate-100">
                    Active Frame
                  </span>
                  <span>
                    {frame.event} · line {frame.line}:{frame.column}
                  </span>
                </div>
                <div className="font-mono text-[13px] text-slate-800 dark:text-slate-200">
                  {frame.function}() — {frame.note || "executing statement"}
                </div>
                <input
                  type="range"
                  min={0}
                  max={Math.max(0, trace.length - 1)}
                  value={frameIndex}
                  onChange={(e) => setFrameIndex(Number(e.target.value))}
                  className="w-full accent-blue-700"
                  aria-label="Debug trace timeline"
                />
              </div>

              {/* Call Stack */}
              <div className="bg-white dark:bg-[#111827] border border-slate-200 dark:border-[#232f44] rounded-lg overflow-hidden">
                <div className="px-4 py-2.5 border-b border-slate-200 dark:border-[#232f44] text-[12px] font-semibold text-slate-700 dark:text-slate-300">
                  Call Stack ({frame.callStack.length})
                </div>
                <div className="divide-y divide-slate-100 dark:divide-[#1e293b] max-h-36 overflow-auto atto-scroll">
                  {[...frame.callStack].reverse().map((fn, idx) => (
                    <div
                      key={`${fn}-${idx}`}
                      className={`px-4 py-2 font-mono text-[12px] flex items-center justify-between ${
                        idx === 0
                          ? "text-blue-700 dark:text-blue-400 font-medium bg-blue-50/40 dark:bg-blue-950/20"
                          : "text-slate-600 dark:text-slate-400"
                      }`}
                    >
                      <span>{fn}()</span>
                      <span className="tabular-nums text-slate-400">#{frame.callStack.length - idx}</span>
                    </div>
                  ))}
                </div>
              </div>

              {/* Locals */}
              <div className="flex-1 bg-white dark:bg-[#111827] border border-slate-200 dark:border-[#232f44] rounded-lg overflow-hidden flex flex-col min-h-[140px]">
                <div className="px-4 py-2.5 border-b border-slate-200 dark:border-[#232f44] text-[12px] font-semibold text-slate-700 dark:text-slate-300">
                  Local Variables ({frame.locals.length})
                </div>
                {frame.locals.length === 0 ? (
                  <div className="p-4 text-[13px] text-slate-500 dark:text-slate-400">
                    No local variables in scope at this frame.
                  </div>
                ) : (
                  <div className="overflow-auto atto-scroll flex-1">
                    <table className="w-full text-left border-collapse">
                      <thead>
                        <tr className="border-b border-slate-200 dark:border-[#232f44] text-[11px] font-medium text-slate-500 dark:text-slate-400">
                          <th className="px-4 py-2">Variable</th>
                          <th className="px-4 py-2">Value</th>
                        </tr>
                      </thead>
                      <tbody className="divide-y divide-slate-100 dark:divide-[#1e293b] font-mono text-[12px]">
                        {frame.locals.map((v) => (
                          <tr key={v.name}>
                            <td className="px-4 py-2 text-slate-800 dark:text-slate-200">{v.name}</td>
                            <td className="px-4 py-2 text-blue-700 dark:text-blue-400 break-all">{v.value}</td>
                          </tr>
                        ))}
                      </tbody>
                    </table>
                  </div>
                )}
              </div>

              {/* Output Snapshot */}
              <div className="bg-slate-950 text-slate-100 rounded-lg p-3.5 font-mono text-[12px] leading-5 max-h-32 overflow-auto atto-scroll">
                <div className="text-[11px] text-slate-400 mb-1">Console output so far</div>
                <pre className="whitespace-pre-wrap">{frame.stdout || "(no output emitted yet)"}</pre>
              </div>
            </>
          )}
        </div>
      </div>
    </div>
  );
};
