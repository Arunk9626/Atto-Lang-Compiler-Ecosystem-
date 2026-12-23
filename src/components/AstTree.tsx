import React, { useState } from "react";
import { ChevronDown, ChevronRight } from "lucide-react";

interface AstNodeViewProps {
  name?: string;
  value: unknown;
  depth?: number;
}

const AstNodeView: React.FC<AstNodeViewProps> = ({ name, value, depth = 0 }) => {
  const [open, setOpen] = useState(depth < 2);

  if (value === null || value === undefined) {
    return (
      <div className="pl-4 py-0.5 font-mono text-[12px] text-slate-500 dark:text-slate-400">
        {name ? <span className="text-slate-700 dark:text-slate-300">{name}: </span> : null}
        <span>null</span>
      </div>
    );
  }

  if (typeof value !== "object") {
    const color =
      typeof value === "string"
        ? "text-emerald-700 dark:text-emerald-400"
        : typeof value === "number"
        ? "text-blue-700 dark:text-blue-400"
        : "text-amber-700 dark:text-amber-400";
    return (
      <div className="pl-4 py-0.5 font-mono text-[12px]">
        {name ? <span className="text-slate-600 dark:text-slate-400">{name}: </span> : null}
        <span className={color}>{typeof value === "string" ? `"${value}"` : String(value)}</span>
      </div>
    );
  }

  if (Array.isArray(value)) {
    if (value.length === 0) {
      return (
        <div className="pl-4 py-0.5 font-mono text-[12px] text-slate-500">
          {name ? <span className="text-slate-600 dark:text-slate-400">{name}: </span> : null}
          <span>[]</span>
        </div>
      );
    }
    return (
      <div className="pl-3">
        <button
          type="button"
          onClick={() => setOpen(!open)}
          className="flex items-center gap-1 py-0.5 font-mono text-[12px] text-slate-700 dark:text-slate-300 hover:text-blue-700 dark:hover:text-blue-400"
        >
          {open ? <ChevronDown className="w-3.5 h-3.5" /> : <ChevronRight className="w-3.5 h-3.5" />}
          <span>{name ?? "list"}</span>
          <span className="text-slate-400 dark:text-slate-500">({value.length})</span>
        </button>
        {open && (
          <div className="pl-3 border-l border-slate-200 dark:border-[#232f44] ml-1.5">
            {value.map((item, idx) => (
              <AstNodeView key={idx} name={`[${idx}]`} value={item} depth={depth + 1} />
            ))}
          </div>
        )}
      </div>
    );
  }

  const record = value as Record<string, unknown>;
  const nodeLabel = typeof record.node === "string" ? record.node : undefined;
  const entries = Object.entries(record).filter(([k]) => k !== "node");

  return (
    <div className="pl-3">
      <button
        type="button"
        onClick={() => setOpen(!open)}
        className="flex items-center gap-1.5 py-0.5 font-mono text-[12px] hover:text-blue-700 dark:hover:text-blue-400 text-left"
      >
        {open ? <ChevronDown className="w-3.5 h-3.5 text-slate-400" /> : <ChevronRight className="w-3.5 h-3.5 text-slate-400" />}
        {name ? <span className="text-slate-600 dark:text-slate-400">{name}:</span> : null}
        {nodeLabel ? (
          <span className="font-semibold text-slate-900 dark:text-slate-100">{nodeLabel}</span>
        ) : (
          <span className="text-slate-700 dark:text-slate-300">object</span>
        )}
        {typeof record.type === "string" && record.type !== "unknown" && (
          <span className="text-slate-400 dark:text-slate-500">· {record.type}</span>
        )}
      </button>
      {open && (
        <div className="pl-3 border-l border-slate-200 dark:border-[#232f44] ml-1.5">
          {entries.map(([k, v]) => (
            <AstNodeView key={k} name={k} value={v} depth={depth + 1} />
          ))}
        </div>
      )}
    </div>
  );
};

export const AstTree: React.FC<{ ast?: Record<string, unknown> }> = ({ ast }) => {
  if (!ast) {
    return (
      <div className="p-6 text-sm text-slate-500 dark:text-slate-400">
        No AST available. Run the compiler on a valid Atto-Lang source file to inspect the parsed tree.
      </div>
    );
  }
  return (
    <div className="p-3 overflow-auto atto-scroll h-full">
      <AstNodeView value={ast} depth={0} />
    </div>
  );
};
