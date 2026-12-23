import React, { useEffect, useState } from "react";
import { FileCode2, FolderOpen } from "lucide-react";
import type { RepoFileEntry } from "../types";
import { highlightAttoCode } from "../utils/attoSyntax";

interface RepoViewProps {
  onLoadExampleIntoWorkbench?: (name: string, content: string) => void;
}

export const RepoView: React.FC<RepoViewProps> = ({ onLoadExampleIntoWorkbench }) => {
  const [files, setFiles] = useState<RepoFileEntry[]>([]);
  const [selectedPath, setSelectedPath] = useState<string>("");
  const [content, setContent] = useState<string>("");
  const [loading, setLoading] = useState(false);

  useEffect(() => {
    fetch("/api/repo/tree")
      .then((r) => r.json())
      .then((d) => {
        const list: RepoFileEntry[] = d.files || [];
        setFiles(list);
        const preferred = list.find((f) => f.path === "compiler/cli/main.cpp") || list[0];
        if (preferred) loadFile(preferred.path);
      })
      .catch(() => setFiles([]));
  }, []);

  const loadFile = async (filePath: string) => {
    setSelectedPath(filePath);
    setLoading(true);
    try {
      const res = await fetch(`/api/repo/file?path=${encodeURIComponent(filePath)}`);
      const data = await res.json();
      setContent(data.content ?? data.error ?? "");
    } catch {
      setContent("Unable to load file.");
    } finally {
      setLoading(false);
    }
  };

  const formatBytes = (b: number) =>
    b < 1024 ? `${b} B` : `${(b / 1024).toFixed(1)} KB`;

  return (
    <div className="space-y-4">
      <div className="pb-4 border-b border-slate-200 dark:border-[#232f44] flex flex-wrap items-center justify-between gap-3">
        <div>
          <h2 className="text-xl font-semibold text-slate-900 dark:text-slate-100">
            Atto-Lang Source Repository
          </h2>
          <p className="text-[13px] text-slate-600 dark:text-slate-400">
            Browse the live C++20 compiler, CMake build file, unit tests, examples, and documentation files in this workspace.
          </p>
        </div>
        {selectedPath.endsWith(".atto") && onLoadExampleIntoWorkbench && (
          <button
            type="button"
            onClick={() => onLoadExampleIntoWorkbench(selectedPath.split("/").pop() || selectedPath, content)}
            className="px-3.5 py-2 text-[13px] font-medium rounded-md border border-blue-700 text-blue-700 hover:bg-blue-50 dark:border-blue-500 dark:text-blue-400 dark:hover:bg-blue-950/40 whitespace-nowrap shrink-0"
          >
            Open in Workbench
          </button>
        )}
      </div>

      <div className="grid grid-cols-1 lg:grid-cols-12 gap-5 items-stretch">
        <div className="lg:col-span-4 bg-white dark:bg-[#111827] border border-slate-200 dark:border-[#232f44] rounded-lg overflow-hidden flex flex-col max-h-[600px]">
          <div className="px-4 py-2.5 border-b border-slate-200 dark:border-[#232f44] flex items-center gap-2 text-[12px] font-semibold text-slate-700 dark:text-slate-300">
            <FolderOpen className="w-4 h-4 text-slate-400" />
            <span>Project Files ({files.length})</span>
          </div>
          <div className="overflow-auto atto-scroll divide-y divide-slate-100 dark:divide-[#1e293b]">
            {files.map((f) => {
              const active = f.path === selectedPath;
              return (
                <button
                  key={f.path}
                  type="button"
                  onClick={() => loadFile(f.path)}
                  className={`w-full px-4 py-2 text-left flex items-center justify-between gap-2 text-[12px] transition-colors ${
                    active
                      ? "bg-blue-50 dark:bg-blue-950/40 text-blue-800 dark:text-blue-300 font-medium"
                      : "text-slate-700 dark:text-slate-300 hover:bg-slate-50 dark:hover:bg-slate-800/40"
                  }`}
                >
                  <span className="inline-flex items-center gap-2 truncate font-mono">
                    <FileCode2 className="w-3.5 h-3.5 shrink-0 opacity-60" />
                    <span className="truncate">{f.path}</span>
                  </span>
                  <span className="text-slate-400 tabular-nums shrink-0">{formatBytes(f.size)}</span>
                </button>
              );
            })}
          </div>
        </div>

        <div className="lg:col-span-8 bg-white dark:bg-[#1e1e1e] border border-slate-200 dark:border-[#2d2d2d] rounded-lg overflow-hidden flex flex-col max-h-[600px]">
          <div className="px-4 py-2.5 border-b border-slate-200 dark:border-[#2d2d2d] flex items-center justify-between text-[12px]">
            <span className="font-mono font-medium text-slate-900 dark:text-slate-100 truncate">
              {selectedPath || "Select a file"}
            </span>
            <span className="text-slate-400 tabular-nums">
              {content ? `${content.split("\n").length} lines` : ""}
            </span>
          </div>
          {loading ? (
            <div className="flex-1 p-4 font-mono text-[12px] text-slate-500">Loading file...</div>
          ) : selectedPath.endsWith(".atto") ? (
            <div className="flex-1 p-4 overflow-auto atto-scroll font-mono text-[12px] leading-5">
              {highlightAttoCode(content).map((nodes, idx) => (
                <div key={idx} className="whitespace-pre">
                  {nodes}
                </div>
              ))}
            </div>
          ) : (
            <pre className="flex-1 p-4 overflow-auto atto-scroll font-mono text-[12px] leading-5 text-slate-800 dark:text-[#d4d4d4] bg-white dark:bg-[#1e1e1e]">
              {content}
            </pre>
          )}
        </div>
      </div>
    </div>
  );
};
