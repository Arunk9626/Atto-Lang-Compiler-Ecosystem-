export type AttocCommand =
  | "run"
  | "check"
  | "compile"
  | "build"
  | "emit-ir"
  | "optimize"
  | "debug";

export interface DiagnosticItem {
  code: string;
  severity: "error" | "warning" | "note";
  stage: string;
  file: string;
  line: number;
  column: number;
  message: string;
  sourceLine: string;
  suggestion: string;
}

export interface TokenItem {
  kind: string;
  lexeme: string;
  line: number;
  column: number;
}

export interface SymbolItem {
  scope: string;
  name: string;
  type: string;
  const: boolean;
  line: number;
}

export interface OptStats {
  level: number;
  instructionsBefore: number;
  instructionsAfter: number;
  constantsFolded: number;
  algebraicSimplifications: number;
  deadCodeRemoved: number;
  copiesPropagated: number;
}

export interface DebugFrame {
  step: number;
  line: number;
  column: number;
  function: string;
  event: "line" | "call" | "return" | "print" | "breakpoint";
  note: string;
  stdout: string;
  callStack: string[];
  locals: Array<{ name: string; value: string }>;
}

export interface CompileResult {
  ok: boolean;
  command: string;
  version: string;
  file: string;
  target: string;
  optLevel: number;
  llvmApiLinked: boolean;
  durationMs: number;
  tokenCount: number;
  errorCount: number;
  warningCount: number;
  diagnostics: DiagnosticItem[];
  symbols: SymbolItem[];
  attoIrRaw: string;
  attoIrOpt: string;
  llvmIr: string;
  optStats: OptStats;
  builtNative?: boolean;
  buildMessage?: string;
  nativeRunStdout?: string;
  nativeRunExitCode?: number;
  nativeRunSizeBytes?: number;
  stdout: string;
  exitCode: number;
  stepsExecuted: number;
  tokens?: TokenItem[];
  ast?: Record<string, unknown>;
  trace?: DebugFrame[];
  error?: string;
}

export interface ExampleFile {
  name: string;
  title: string;
  content: string;
}

export interface UnitTestItem {
  id: string;
  category: string;
  name: string;
  passed: boolean;
  detail: string;
  durationMs: number;
}

export interface TestSuiteResult {
  compilerVersion: string;
  total: number;
  passed: number;
  failed: number;
  durationMs: number;
  executedAt: string;
  command: string;
  environment: string;
  results: UnitTestItem[];
}

export interface EnvInfo {
  attocBuilt: boolean;
  attocVersion: string;
  gpp: string;
  cmake: string;
  llvmConfig: string;
  python: string;
  node: string;
  aiConfigured: boolean;
  platform: string;
}

export interface RepoFileEntry {
  path: string;
  type: "file" | "dir";
  size: number;
}

export interface AiAssistResponse {
  ok: boolean;
  verified?: boolean;
  model?: string;
  summary?: string;
  explanation?: string;
  suggestedCode?: string;
  keyNotes?: string[];
  error?: string;
}
