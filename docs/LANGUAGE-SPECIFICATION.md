# AttoLang Language Specification (v0.1.0)

**File Extension:** `.atto`  
**Typing:** Static with optional local inference  
**Created & Developed:** Alex D Mills (An Original AI-Powered Application)

## 1. Lexical Elements

- **Line Comments:** `// comment`
- **Block Comments:** `/* comment */`
- **Keywords:** `let`, `const`, `fn`, `return`, `if`, `else`, `while`, `for`, `break`, `continue`, `struct`, `import`, `true`, `false`
- **Built-in Types:** `int` (64-bit signed), `float` (64-bit IEEE-754), `bool`, `string`, `void`, `[T]` (dynamic array)

## 2. Grammar (EBNF Summary)

```ebnf
program     ::= (import_decl | struct_decl | fn_decl | var_decl)* EOF
import_decl ::= "import" STRING ";"
struct_decl ::= "struct" IDENT "{" (IDENT ":" type (";" | ",")?)* "}"
fn_decl     ::= "fn" IDENT "(" params? ")" ("->" type)? block
var_decl    ::= ("let" | "const") IDENT (":" type)? ("=" expr)? ";"
stmt        ::= var_decl | assign_stmt | expr_stmt | block | if_stmt
              | while_stmt | for_stmt | return_stmt | "break" ";" | "continue" ";"
expr        ::= logical_or
```

## 3. Precedence (Lowest to Highest)

1. `||`
2. `&&`
3. `==`, `!=`
4. `<`, `<=`, `>`, `>=`
5. `+`, `-`
6. `*`, `/`, `%`
7. Unary `-`, `!`
8. Postfix `f(...)`, `obj.field`, `arr[index]`
9. Primary literals, identifiers, `Struct { field: val }`, `[a, b]`, `(expr)`

## 4. Standard Library Built-ins (v0.1.0)

- **I/O:** `print(...)`, `println(...)`
- **Math:** `abs(x)`, `min(a, b)`, `max(a, b)`, `pow(a, b)`, `sqrt(x)`, `floor(x)`, `ceil(x)`
- **Strings & Arrays:** `len(x)`, `substr(s, start, count)`, `upper(s)`, `lower(s)`, `contains(s, sub)`, `push(arr, val)`
- **Conversion & Checks:** `to_string(x)`, `to_int(x)`, `to_float(x)`, `assert(cond, msg)`
