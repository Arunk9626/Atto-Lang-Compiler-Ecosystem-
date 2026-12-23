import React from "react";

const KEYWORDS = new Set([
  "let",
  "const",
  "fn",
  "return",
  "if",
  "else",
  "while",
  "for",
  "break",
  "continue",
  "struct",
  "import",
  "true",
  "false",
]);

const TYPES = new Set(["int", "float", "bool", "string", "void"]);

const BUILTINS = new Set([
  "print",
  "println",
  "abs",
  "min",
  "max",
  "pow",
  "sqrt",
  "floor",
  "ceil",
  "len",
  "substr",
  "upper",
  "lower",
  "contains",
  "to_string",
  "to_int",
  "to_float",
  "push",
  "assert",
]);

const TOKEN_REGEX =
  /(\/\/[^\n]*|\/\*[\s\S]*?\*\/|"(?:\\.|[^"\\])*"|\b\d+(?:\.\d+)?\b|\b[A-Za-z_][A-Za-z0-9_]*\b|->|==|!=|<=|>=|&&|\|\||[+\-*/%=!<>(){}\[\],;:.])/g;

/**
 * VS Code Dark+ / Light+ inspired token colors for AttoLang (.atto).
 */
export function highlightAttoLine(line: string, inBlockComment: boolean): {
  nodes: React.ReactNode[];
  endsInBlockComment: boolean;
} {
  if (!line) {
    return { nodes: [" "], endsInBlockComment: inBlockComment };
  }

  let nodes: React.ReactNode[] = [];
  let cursor = 0;
  let blockComment = inBlockComment;

  if (blockComment) {
    const closeIdx = line.indexOf("*/");
    if (closeIdx === -1) {
      return {
        nodes: [
          <span key="bc-full" className="text-[#6a9955] dark:text-[#6a9955] italic">
            {line}
          </span>,
        ],
        endsInBlockComment: true,
      };
    }
    const part = line.slice(0, closeIdx + 2);
    nodes.push(
      <span key="bc-end" className="text-[#6a9955] dark:text-[#6a9955] italic">
        {part}
      </span>
    );
    cursor = closeIdx + 2;
    blockComment = false;
  }

  const rest = line.slice(cursor);
  let lastIdx = 0;
  let keyCounter = 0;

  // Detect unclosed block comment start on this line
  const matches = Array.from(rest.matchAll(TOKEN_REGEX));

  for (const m of matches) {
    const start = m.index ?? 0;
    const text = m[0];

    if (start > lastIdx) {
      const gap = rest.slice(lastIdx, start);
      nodes.push(<span key={`g-${keyCounter++}`}>{gap}</span>);
    }

    const afterChar = rest[start + text.length];

    if (text.startsWith("//")) {
      nodes.push(
        <span key={`c-${keyCounter++}`} className="text-[#008000] dark:text-[#6a9955] italic">
          {text}
        </span>
      );
    } else if (text.startsWith("/*")) {
      nodes.push(
        <span key={`bc-${keyCounter++}`} className="text-[#008000] dark:text-[#6a9955] italic">
          {text}
        </span>
      );
    } else if (text.startsWith('"')) {
      nodes.push(
        <span key={`s-${keyCounter++}`} className="text-[#a31515] dark:text-[#ce9178]">
          {text}
        </span>
      );
    } else if (/^\d/.test(text)) {
      nodes.push(
        <span key={`n-${keyCounter++}`} className="text-[#098658] dark:text-[#b5cea8]">
          {text}
        </span>
      );
    } else if (KEYWORDS.has(text)) {
      const isBool = text === "true" || text === "false";
      const isControl =
        text === "if" ||
        text === "else" ||
        text === "while" ||
        text === "for" ||
        text === "return" ||
        text === "break" ||
        text === "continue" ||
        text === "import";
      nodes.push(
        <span
          key={`k-${keyCounter++}`}
          className={
            isControl
              ? "text-[#af00db] dark:text-[#c586c0] font-medium"
              : isBool
              ? "text-[#0000ff] dark:text-[#569cd6] font-medium"
              : "text-[#0000ff] dark:text-[#569cd6] font-medium"
          }
        >
          {text}
        </span>
      );
    } else if (TYPES.has(text)) {
      nodes.push(
        <span key={`t-${keyCounter++}`} className="text-[#267f99] dark:text-[#4ec9b0]">
          {text}
        </span>
      );
    } else if (BUILTINS.has(text) || afterChar === "(") {
      nodes.push(
        <span key={`f-${keyCounter++}`} className="text-[#795e26] dark:text-[#dcdcaa]">
          {text}
        </span>
      );
    } else if (/^[A-Z]/.test(text)) {
      // Struct / Type names (PascalCase)
      nodes.push(
        <span key={`ty-${keyCounter++}`} className="text-[#267f99] dark:text-[#4ec9b0]">
          {text}
        </span>
      );
    } else if (/^[A-Za-z_]/.test(text)) {
      nodes.push(
        <span key={`v-${keyCounter++}`} className="text-[#001080] dark:text-[#9cdcfe]">
          {text}
        </span>
      );
    } else if (text === "->") {
      nodes.push(
        <span key={`op-${keyCounter++}`} className="text-[#af00db] dark:text-[#c586c0]">
          {text}
        </span>
      );
    } else {
      nodes.push(
        <span key={`p-${keyCounter++}`} className="text-[#334155] dark:text-[#d4d4d4]">
          {text}
        </span>
      );
    }

    lastIdx = start + text.length;
  }

  if (lastIdx < rest.length) {
    const tail = rest.slice(lastIdx);
    const openBlockIdx = tail.indexOf("/*");
    if (openBlockIdx !== -1 && tail.indexOf("*/", openBlockIdx + 2) === -1) {
      if (openBlockIdx > 0) {
        nodes.push(<span key={`tail-${keyCounter++}`}>{tail.slice(0, openBlockIdx)}</span>);
      }
      nodes.push(
        <span key={`bc-open-${keyCounter++}`} className="text-[#008000] dark:text-[#6a9955] italic">
          {tail.slice(openBlockIdx)}
        </span>
      );
      blockComment = true;
    } else {
      nodes.push(<span key={`tail-${keyCounter++}`}>{tail}</span>);
    }
  }

  return { nodes, endsInBlockComment: blockComment };
}

export function highlightAttoCode(code: string): React.ReactNode[][] {
  const lines = code.split("\n");
  let inBlockComment = false;
  return lines.map((line) => {
    const res = highlightAttoLine(line, inBlockComment);
    inBlockComment = res.endsInBlockComment;
    return res.nodes;
  });
}
