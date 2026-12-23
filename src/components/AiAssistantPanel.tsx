import React, { useState } from "react";
import { AlertCircle, Check, Loader2, Send } from "lucide-react";
import type { AiAssistResponse, DiagnosticItem } from "../types";

interface AiAssistantPanelProps {
  source: string;
  diagnostics: DiagnosticItem[];
  llvmIr: string;
  aiConfigured: boolean;
  onApplyCode: (newCode: string) => void;
  presetTask?: string;
}

const TASKS = [
  { id: "explain_errors", label: "Explain Errors" },
  { id: "explain_syntax", label: "Explain Syntax" },
  { id: "explain_llvm", label: "Explain LLVM IR" },
  { id: "optimize", label: "Suggest Optimizations" },
  { id: "generate", label: "Write Atto-Lang Code" },
];

export const AiAssistantPanel: React.FC<AiAssistantPanelProps> = ({
  source,
  diagnostics,
  llvmIr,
  aiConfigured,
  onApplyCode,
  presetTask,
}) => {
  const [task, setTask] = useState(presetTask || "explain_errors");
  const [prompt, setPrompt] = useState("");
  const [loading, setLoading] = useState(false);
  const [response, setResponse] = useState<AiAssistResponse | null>(null);
  const [error, setError] = useState<string | null>(null);
  const [applied, setApplied] = useState(false);

  const handleSubmit = async (e: React.FormEvent) => {
    e.preventDefault();
    setLoading(true);
    setError(null);
    setApplied(false);
    try {
      const res = await fetch("/api/ai/assist", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ task, prompt, source, diagnostics, llvmIr }),
      });
      const data: AiAssistResponse = await res.json();
      if (!res.ok || !data.ok) {
        setError(data.error || "Unable to complete AI assistant request.");
      } else {
        setResponse(data);
      }
    } catch {
      setError("Network error contacting the AI assistant endpoint.");
    } finally {
      setLoading(false);
    }
  };

  return (
    <div className="flex flex-col h-full overflow-auto atto-scroll p-4 gap-4">
      <div className="space-y-1">
        <div className="flex items-center justify-between gap-3">
          <h3 className="text-sm font-semibold text-slate-900 dark:text-slate-100">
            Optional AI Coding Assistant
          </h3>
          <span className="text-[12px] text-slate-500 dark:text-slate-400">
            {aiConfigured ? "Gemini ready · Optional" : "Not configured · Core compiler independent"}
          </span>
        </div>
        <p className="text-[13px] text-slate-600 dark:text-slate-400 leading-relaxed">
          Grounded in the official Atto-Lang v0.1.0 specification. Suggestions are never applied automatically and should always be verified by running <code className="text-xs px-1 py-0.5 rounded bg-slate-100 dark:bg-slate-800">attoc</code>.
        </p>
      </div>

      {/* Task selector */}
      <div className="flex flex-wrap gap-1.5">
        {TASKS.map((t) => (
          <button
            key={t.id}
            type="button"
            onClick={() => setTask(t.id)}
            className={`px-3 py-1.5 text-[12px] font-medium rounded-md transition-colors whitespace-nowrap shrink-0 ${
              task === t.id
                ? "bg-blue-700 text-white dark:bg-blue-600"
                : "bg-slate-100 text-slate-700 hover:bg-slate-200 dark:bg-slate-800 dark:text-slate-300 dark:hover:bg-slate-700"
            }`}
          >
            {t.label}
          </button>
        ))}
      </div>

      {/* Prompt input */}
      <form onSubmit={handleSubmit} className="space-y-2.5">
        <textarea
          value={prompt}
          onChange={(e) => setPrompt(e.target.value)}
          rows={3}
          placeholder="Ask about a compiler error, syntax rule, LLVM IR instruction, or request an Atto-Lang function..."
          className="w-full rounded-md border border-slate-200 dark:border-[#232f44] bg-white dark:bg-[#0d1422] px-3 py-2 text-[13px] text-slate-900 dark:text-slate-100 placeholder:text-slate-400 focus:outline-none focus:ring-2 focus:ring-blue-600/30"
        />
        <div className="flex items-center justify-between gap-2">
          <span className="text-[12px] text-slate-500 dark:text-slate-400">
            Includes current code &amp; {diagnostics.length} diagnostic{diagnostics.length === 1 ? "" : "s"}
          </span>
          <button
            type="submit"
            disabled={loading || !aiConfigured}
            className="inline-flex items-center gap-2 px-4 py-2 text-[13px] font-medium rounded-md bg-blue-700 hover:bg-blue-800 disabled:opacity-50 disabled:cursor-not-allowed text-white transition-colors whitespace-nowrap shrink-0"
          >
            {loading ? <Loader2 className="w-4 h-4 animate-spin" /> : <Send className="w-3.5 h-3.5" />}
            {loading ? "Analyzing..." : "Ask Assistant"}
          </button>
        </div>
      </form>

      {error && (
        <div className="flex items-start gap-2.5 p-3 rounded-md border border-red-200 dark:border-red-900/60 bg-red-50/70 dark:bg-red-950/30 text-[13px] text-red-800 dark:text-red-300">
          <AlertCircle className="w-4 h-4 shrink-0 mt-0.5" />
          <span>{error}</span>
        </div>
      )}

      {!aiConfigured && !error && (
        <div className="p-3 rounded-md border border-slate-200 dark:border-[#232f44] bg-slate-50 dark:bg-[#0d1422] text-[13px] text-slate-600 dark:text-slate-400">
          The optional AI assistant requires a Gemini secret configured in <strong>Settings &gt; Secrets</strong>. All compiler stages, LLVM IR emission, optimizer passes, debugger traces, and unit tests run completely offline without AI.
        </div>
      )}

      {response && response.ok && (
        <div className="space-y-4 pt-3 border-t border-slate-200 dark:border-[#232f44]">
          <div className="space-y-1.5">
            <div className="flex items-center justify-between gap-2 text-[12px] text-slate-500 dark:text-slate-400">
              <span className="font-medium text-slate-700 dark:text-slate-300">
                Assistant Analysis
              </span>
              <span>Unverified until compiled with attoc</span>
            </div>
            <p className="text-[14px] font-semibold text-slate-900 dark:text-slate-100">
              {response.summary}
            </p>
            <p className="text-[13px] text-slate-700 dark:text-slate-300 leading-relaxed whitespace-pre-wrap">
              {response.explanation}
            </p>
          </div>

          {response.keyNotes && response.keyNotes.length > 0 && (
            <ul className="space-y-1 text-[13px] text-slate-600 dark:text-slate-400 list-disc pl-5">
              {response.keyNotes.map((note, idx) => (
                <li key={idx}>{note}</li>
              ))}
            </ul>
          )}

          {response.suggestedCode && response.suggestedCode.trim().length > 0 && (
            <div className="space-y-2">
              <div className="flex items-center justify-between gap-2">
                <span className="text-[12px] font-medium text-slate-700 dark:text-slate-300">
                  Proposed Atto-Lang Code
                </span>
                <button
                  type="button"
                  onClick={() => {
                    onApplyCode(response.suggestedCode!);
                    setApplied(true);
                  }}
                  className="inline-flex items-center gap-1.5 px-3 py-1.5 text-[12px] font-medium rounded-md border border-blue-700 text-blue-700 hover:bg-blue-50 dark:border-blue-500 dark:text-blue-400 dark:hover:bg-blue-950/50 transition-colors whitespace-nowrap shrink-0"
                >
                  {applied ? <Check className="w-3.5 h-3.5" /> : null}
                  {applied ? "Applied — Recompiling" : "Approve, Apply & Compile"}
                </button>
              </div>
              <pre className="p-3 rounded-md bg-slate-950 text-slate-100 font-mono text-[12px] leading-5 overflow-x-auto atto-scroll">
                {response.suggestedCode}
              </pre>
            </div>
          )}
        </div>
      )}
    </div>
  );
};
