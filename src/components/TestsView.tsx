import React, { useMemo, useState } from "react";
import { CheckCircle2, Play, Search, XCircle } from "lucide-react";
import type { TestSuiteResult } from "../types";

interface TestsViewProps {
  suite: TestSuiteResult | null;
  loading: boolean;
  onRunTests: () => void;
}

export const TestsView: React.FC<TestsViewProps> = ({ suite, loading, onRunTests }) => {
  const [category, setCategory] = useState("All");
  const [query, setQuery] = useState("");

  const categories = useMemo(() => {
    if (!suite) return ["All"];
    const set = new Set<string>();
    suite.results.forEach((r) => set.add(r.category));
    return ["All", ...Array.from(set)];
  }, [suite]);

  const filtered = useMemo(() => {
    if (!suite) return [];
    return suite.results.filter((r) => {
      if (category !== "All" && r.category !== category) return false;
      if (query.trim()) {
        const q = query.toLowerCase();
        return (
          r.id.toLowerCase().includes(q) ||
          r.name.toLowerCase().includes(q) ||
          r.category.toLowerCase().includes(q) ||
          r.detail.toLowerCase().includes(q)
        );
      }
      return true;
    });
  }, [suite, category, query]);

  return (
    <div className="space-y-6">
      <div className="flex flex-wrap items-end justify-between gap-4 pb-5 border-b border-slate-200 dark:border-[#232f44]">
        <div className="space-y-1">
          <h2 className="text-xl font-semibold text-slate-900 dark:text-slate-100">
            C++20 Compiler Test Suite
          </h2>
          <p className="text-[13px] text-slate-600 dark:text-slate-400">
            Executes the compiled <code className="font-mono text-xs">./build/atto_tests</code> binary directly against lexer, parser, semantic analyzer, type checker, IR optimizer, LLVM IR emitter, stdlib, and debugger modules.
          </p>
        </div>
        <button
          type="button"
          onClick={onRunTests}
          disabled={loading}
          className="inline-flex items-center gap-2 px-4 py-2 text-[13px] font-medium rounded-md bg-blue-700 hover:bg-blue-800 disabled:opacity-50 text-white transition-colors whitespace-nowrap shrink-0"
        >
          <Play className="w-3.5 h-3.5" />
          {loading ? "Running Tests..." : "Run Test Suite"}
        </button>
      </div>

      {suite && (
        <>
          {/* Summary strip — clean typographic KPI row */}
          <div className="grid grid-cols-2 md:grid-cols-4 gap-6 py-4 border-b border-slate-200 dark:border-[#232f44] tabular-nums">
            <div>
              <div className="text-[12px] text-slate-500 dark:text-slate-400">Passed</div>
              <div className="text-2xl font-semibold text-emerald-700 dark:text-emerald-400 mt-0.5">
                {suite.passed}/{suite.total}
              </div>
            </div>
            <div>
              <div className="text-[12px] text-slate-500 dark:text-slate-400">Failed</div>
              <div className="text-2xl font-semibold text-slate-900 dark:text-slate-100 mt-0.5">
                {suite.failed}
              </div>
            </div>
            <div>
              <div className="text-[12px] text-slate-500 dark:text-slate-400">Total Duration</div>
              <div className="text-2xl font-semibold text-slate-900 dark:text-slate-100 mt-0.5">
                {suite.durationMs.toFixed(2)} ms
              </div>
            </div>
            <div>
              <div className="text-[12px] text-slate-500 dark:text-slate-400">Compiler Version</div>
              <div className="text-2xl font-semibold text-slate-900 dark:text-slate-100 mt-0.5">
                v{suite.compilerVersion}
              </div>
            </div>
          </div>

          <div className="text-[12px] text-slate-500 dark:text-slate-400 flex flex-wrap gap-x-3 gap-y-1 tabular-nums">
            <span>Command: <code className="font-mono text-slate-700 dark:text-slate-300">{suite.command}</code></span>
            <span aria-hidden="true">·</span>
            <span>Environment: {suite.environment}</span>
            <span aria-hidden="true">·</span>
            <span>Executed: {new Date(suite.executedAt).toLocaleString()}</span>
          </div>

          {/* Filter controls */}
          <div className="flex flex-wrap items-center justify-between gap-3">
            <div className="flex flex-wrap items-center gap-1 p-1 bg-slate-100 dark:bg-[#182132] rounded-lg">
              {categories.map((cat) => (
                <button
                  key={cat}
                  type="button"
                  onClick={() => setCategory(cat)}
                  className={`px-3 py-1 text-[12px] font-medium rounded-md transition-colors whitespace-nowrap shrink-0 ${
                    category === cat
                      ? "bg-white dark:bg-[#0b1019] text-slate-900 dark:text-slate-100 shadow-sm"
                      : "text-slate-600 dark:text-slate-400 hover:text-slate-900 dark:hover:text-slate-200"
                  }`}
                >
                  {cat}
                </button>
              ))}
            </div>

            <div className="relative min-w-[220px]">
              <Search className="w-3.5 h-3.5 text-slate-400 absolute left-3 top-1/2 -translate-y-1/2" />
              <input
                type="text"
                value={query}
                onChange={(e) => setQuery(e.target.value)}
                placeholder="Search test cases..."
                className="w-full pl-8 pr-3 py-1.5 text-[13px] rounded-md border border-slate-200 dark:border-[#232f44] bg-white dark:bg-[#111827] text-slate-900 dark:text-slate-100 placeholder:text-slate-400 focus:outline-none focus:ring-2 focus:ring-blue-600/30"
              />
            </div>
          </div>

          {/* Results Table */}
          <div className="bg-white dark:bg-[#111827] border border-slate-200 dark:border-[#232f44] rounded-lg overflow-hidden">
            <div className="overflow-x-auto">
              <table className="w-full text-left border-collapse">
                <thead>
                  <tr className="border-b border-slate-200 dark:border-[#232f44] bg-slate-50/70 dark:bg-[#0d1422] text-[12px] font-medium text-slate-500 dark:text-slate-400">
                    <th className="px-4 py-2.5 w-16">ID</th>
                    <th className="px-4 py-2.5 w-32">Module</th>
                    <th className="px-4 py-2.5">Test Case</th>
                    <th className="px-4 py-2.5">Actual Output</th>
                    <th className="px-4 py-2.5 w-24 text-right">Time</th>
                    <th className="px-4 py-2.5 w-24 text-right">Result</th>
                  </tr>
                </thead>
                <tbody className="divide-y divide-slate-100 dark:divide-[#1e293b] text-[13px]">
                  {filtered.map((t) => (
                    <tr key={t.id} className="hover:bg-slate-50/80 dark:hover:bg-slate-800/40">
                      <td className="px-4 py-2.5 font-mono text-[12px] text-slate-500 tabular-nums">{t.id}</td>
                      <td className="px-4 py-2.5 text-slate-600 dark:text-slate-400 whitespace-nowrap">{t.category}</td>
                      <td className="px-4 py-2.5 text-slate-900 dark:text-slate-100 font-medium">{t.name}</td>
                      <td className="px-4 py-2.5 font-mono text-[12px] text-slate-600 dark:text-slate-400">{t.detail.trim()}</td>
                      <td className="px-4 py-2.5 font-mono text-[12px] text-slate-500 text-right tabular-nums whitespace-nowrap">
                        {t.durationMs.toFixed(3)} ms
                      </td>
                      <td className="px-4 py-2.5 text-right whitespace-nowrap">
                        {t.passed ? (
                          <span className="inline-flex items-center gap-1 text-[12px] font-medium text-emerald-700 dark:text-emerald-400">
                            <CheckCircle2 className="w-3.5 h-3.5" />
                            Pass
                          </span>
                        ) : (
                          <span className="inline-flex items-center gap-1 text-[12px] font-medium text-red-700 dark:text-red-400">
                            <XCircle className="w-3.5 h-3.5" />
                            Fail
                          </span>
                        )}
                      </td>
                    </tr>
                  ))}
                  {filtered.length === 0 && (
                    <tr>
                      <td colSpan={6} className="px-4 py-8 text-center text-slate-500 dark:text-slate-400">
                        No tests match your current filter.
                      </td>
                    </tr>
                  )}
                </tbody>
              </table>
            </div>
          </div>
        </>
      )}

      {!suite && (
        <div className="p-10 text-center bg-white dark:bg-[#111827] border border-slate-200 dark:border-[#232f44] rounded-lg space-y-3">
          <p className="text-[14px] text-slate-600 dark:text-slate-400">
            Execute the compiled C++20 test suite to record verified pass/fail results.
          </p>
          <button
            type="button"
            onClick={onRunTests}
            disabled={loading}
            className="px-4 py-2 text-[13px] font-medium rounded-md bg-blue-700 hover:bg-blue-800 text-white"
          >
            {loading ? "Running..." : "Run Test Suite"}
          </button>
        </div>
      )}
    </div>
  );
};
