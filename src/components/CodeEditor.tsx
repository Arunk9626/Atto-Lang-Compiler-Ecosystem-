import React, { useMemo, useRef, useState } from "react";
import type { DiagnosticItem } from "../types";
import { highlightAttoCode } from "../utils/attoSyntax";

interface CodeEditorProps {
  value: string;
  onChange?: (val: string) => void;
  readOnly?: boolean;
  diagnostics?: DiagnosticItem[];
  breakpoints: Set<number>;
  onToggleBreakpoint: (line: number) => void;
  activeLine?: number | null;
  highlightLine?: number | null;
}

export const CodeEditor: React.FC<CodeEditorProps> = ({
  value,
  onChange,
  readOnly = false,
  diagnostics = [],
  breakpoints,
  onToggleBreakpoint,
  activeLine = null,
  highlightLine = null,
}) => {
  const gutterRef = useRef<HTMLDivElement>(null);
  const preRef = useRef<HTMLPreElement>(null);
  const textareaRef = useRef<HTMLTextAreaElement>(null);
  const [cursor, setCursor] = useState({ line: 1, col: 1 });

  const lines = useMemo(() => value.split("\n"), [value]);
  const highlightedLines = useMemo(() => highlightAttoCode(value), [value]);

  const diagByLine = useMemo(() => {
    const map = new Map<number, "error" | "warning">();
    for (const d of diagnostics) {
      if (d.severity === "error") {
        map.set(d.line, "error");
      } else if (d.severity === "warning" && !map.has(d.line)) {
        map.set(d.line, "warning");
      }
    }
    return map;
  }, [diagnostics]);

  const syncScroll = () => {
    const ta = textareaRef.current;
    if (!ta) return;
    if (gutterRef.current) gutterRef.current.scrollTop = ta.scrollTop;
    if (preRef.current) {
      preRef.current.scrollTop = ta.scrollTop;
      preRef.current.scrollLeft = ta.scrollLeft;
    }
  };

  const updateCursor = () => {
    const el = textareaRef.current;
    if (!el) return;
    const textBefore = value.slice(0, el.selectionStart ?? 0);
    const parts = textBefore.split("\n");
    setCursor({
      line: parts.length,
      col: parts[parts.length - 1].length + 1,
    });
  };

  const handleKeyDown = (e: React.KeyboardEvent<HTMLTextAreaElement>) => {
    if (readOnly || !onChange) return;
    if (e.key === "Tab") {
      e.preventDefault();
      const el = e.currentTarget;
      const start = el.selectionStart;
      const end = el.selectionEnd;
      const next = value.slice(0, start) + "    " + value.slice(end);
      onChange(next);
      requestAnimationFrame(() => {
        el.selectionStart = el.selectionEnd = start + 4;
      });
    }
  };

  return (
    <div className="flex flex-col h-full min-h-[420px] bg-white dark:bg-[#1e1e1e] border border-slate-200 dark:border-[#2d2d2d] rounded-lg overflow-hidden">
      <div className="flex flex-1 min-h-0 relative overflow-hidden">
        {/* Line number + breakpoint gutter */}
        <div
          ref={gutterRef}
          className="w-12 shrink-0 select-none overflow-hidden bg-slate-50 dark:bg-[#181818] border-r border-slate-200 dark:border-[#2d2d2d] py-3 text-right font-mono text-[12px] leading-6 text-slate-400 dark:text-[#858585] tabular-nums"
          aria-label="Line numbers and breakpoints"
        >
          {lines.map((_, idx) => {
            const lineNum = idx + 1;
            const hasBp = breakpoints.has(lineNum);
            const isExec = activeLine === lineNum;
            const diagSev = diagByLine.get(lineNum);
            return (
              <button
                key={lineNum}
                type="button"
                onClick={() => onToggleBreakpoint(lineNum)}
                title={hasBp ? `Remove breakpoint on line ${lineNum}` : `Toggle breakpoint on line ${lineNum}`}
                className={`w-full h-6 px-2 flex items-center justify-end gap-1.5 hover:bg-slate-200/60 dark:hover:bg-[#2a2d2e] transition-colors ${
                  isExec
                    ? "bg-blue-100/80 dark:bg-[#264f78] text-blue-800 dark:text-white font-semibold"
                    : diagSev === "error"
                    ? "text-red-600 dark:text-[#f48771] font-semibold"
                    : diagSev === "warning"
                    ? "text-amber-600 dark:text-[#cca700]"
                    : ""
                }`}
              >
                <span
                  className={`w-2 h-2 rounded-full shrink-0 ${
                    hasBp ? "bg-red-600 dark:bg-[#e51400]" : "bg-transparent"
                  }`}
                />
                <span>{lineNum}</span>
              </button>
            );
          })}
        </div>

        {/* Colorful VS Code-style code surface */}
        {readOnly ? (
          <div className="flex-1 overflow-auto atto-scroll py-3 font-mono text-[13px] leading-6 bg-white dark:bg-[#1e1e1e]">
            {highlightedLines.map((nodes, idx) => {
              const lineNum = idx + 1;
              const isExec = activeLine === lineNum;
              const isHl = highlightLine === lineNum;
              const diagSev = diagByLine.get(lineNum);
              return (
                <div
                  key={lineNum}
                  className={`px-4 min-h-6 whitespace-pre ${
                    isExec
                      ? "bg-blue-50 dark:bg-[#264f78]/70"
                      : isHl
                      ? "bg-slate-100 dark:bg-[#2a2d2e]"
                      : diagSev === "error"
                      ? "bg-red-50/80 dark:bg-[#5a1d1d]/50"
                      : diagSev === "warning"
                      ? "bg-amber-50/70 dark:bg-[#4d3800]/50"
                      : ""
                  }`}
                >
                  {nodes}
                </div>
              );
            })}
          </div>
        ) : (
          <div className="flex-1 relative min-h-0 overflow-hidden bg-white dark:bg-[#1e1e1e]">
            {/* Highlighted syntax layer (pointer-events-none, synced scroll) */}
            <pre
              ref={preRef}
              aria-hidden="true"
              className="pointer-events-none absolute inset-0 m-0 px-4 py-3 font-mono text-[13px] leading-6 whitespace-pre overflow-hidden text-slate-900 dark:text-[#d4d4d4]"
            >
              {highlightedLines.map((nodes, idx) => {
                const lineNum = idx + 1;
                const isHl = highlightLine === lineNum;
                const diagSev = diagByLine.get(lineNum);
                return (
                  <div
                    key={lineNum}
                    className={`min-h-6 -mx-4 px-4 ${
                      isHl
                        ? "bg-blue-50/80 dark:bg-[#264f78]/45"
                        : diagSev === "error"
                        ? "bg-red-50/80 dark:bg-[#5a1d1d]/40"
                        : diagSev === "warning"
                        ? "bg-amber-50/70 dark:bg-[#4d3800]/35"
                        : ""
                    }`}
                  >
                    {nodes}
                  </div>
                );
              })}
            </pre>

            {/* Interactive transparent editable textarea overlaid seamlessly */}
            <textarea
              ref={textareaRef}
              value={value}
              onChange={(e) => onChange?.(e.target.value)}
              onScroll={syncScroll}
              onClick={updateCursor}
              onKeyUp={updateCursor}
              onKeyDown={handleKeyDown}
              spellCheck={false}
              autoCapitalize="off"
              autoCorrect="off"
              className="code-editor relative z-10 w-full h-full resize-none bg-transparent text-transparent caret-slate-900 dark:caret-white selection:bg-blue-500/25 px-4 py-3 text-[13px] leading-6 outline-none atto-scroll whitespace-pre overflow-auto"
              aria-label="Atto-Lang source code editor"
            />
          </div>
        )}
      </div>

      {/* Quiet bottom status bar */}
      <div className="px-4 py-1.5 border-t border-slate-200 dark:border-[#2d2d2d] bg-slate-50/80 dark:bg-[#181818] flex items-center justify-between text-[12px] text-slate-500 dark:text-[#9da5b4] tabular-nums">
        <div className="flex items-center gap-2">
          <span>Atto-Lang (.atto)</span>
          <span aria-hidden="true">·</span>
          <span>Syntax Highlighting</span>
          <span aria-hidden="true">·</span>
          <span>{lines.length} lines</span>
          {breakpoints.size > 0 && (
            <>
              <span aria-hidden="true">·</span>
              <span>{breakpoints.size} breakpoint{breakpoints.size === 1 ? "" : "s"}</span>
            </>
          )}
        </div>
        <div className="flex items-center gap-2">
          {!readOnly && (
            <span>
              Ln {cursor.line}, Col {cursor.col}
            </span>
          )}
          {readOnly && activeLine !== null && <span>Active line {activeLine}</span>}
        </div>
      </div>
    </div>
  );
};
