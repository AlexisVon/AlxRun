# Alexis Script Language Reference

<div style="page-break-after: always;"></div>

---

# 1. Getting started

```js
var name = $input();
$print("Hello, %1!\n", name);
```

Run:

```bash
Scpt file.axc             # execute a file
Scpt -e '$print("hi");'    # execute inline code (statements need a semicolon)
Scpt -i                    # interactive REPL
Scpt -c file.axc          # compile to .axp
Scpt -x file.axp          # execute the compiled product
```

**Comments**: `//` line comment, `/* */` block comment (not nestable).

```js
// line comment
var x;  // trailing comment
/*
   block comment
   multiple lines
*/
```

<div style="page-break-after: always;"></div>

---

# 2. Keywords + operator precedence

## 2.1 Full keyword table

19 base keywords + 5 constants + 14 builtin function names (reserved, not usable as identifiers):

```text
var    def    if     else   while  for
break  continue  return  import  link  as
try    catch  throw  switch  case   default
remove
true   false  null   nan    inf
```

Builtin function names (reserved words; forbidden as variable / function / parameter / `as` alias):

```text
int   float  string  bool   bytes  vec    map
lst   type   env    here   eval   trap   yield
```

The `$xxx` extension mechanism: the `$` prefix namespace is a lexical-level hard isolation (`$` is a reserved symbol; identifiers do not contain `$`). The base engine is **zero extensions** — any `$xxx` call is a compile error. The host registers extension functions and predefined constants through `engine::set_extend(name, handler)` and `engine::set_define(name, value)`, giving scripts superset capabilities of the engine platform (IO, system interaction, compiler tools, etc.). An unregistered `$xxx` is a compile-time error in the normal compile path; a registered one is a run-time table lookup. (Code compiled at run time by `eval` / `@` parses with no host tables, so there an unregistered `$xxx` is a run-time `NameError`.) Extension functions are registered by the host at its option; they are not inherent to the language.

`map` is a keyword that doubles as the conversion function name, and is not usable as an identifier. `{ }` is always a code block; dictionaries use `map{}`. `[...]` can be used bare (defaults to vec) or spelled explicitly as `vec[...]` / `lst[...]`.

## 2.2 Operator precedence

| Level | Operators | Associativity |
|:----:|--------|:-----:|
| 1 | `,` | left |
| 2 | `= += -= *= /= %= <<= >>= &= \|= ^=` | right |
| 3 | `?:` | right |
| 4 | `\|\|` | left |
| 5 | `&&` | left |
| 6 | `\|` | left |
| 7 | `^` | left |
| 8 | `&` | left |
| 9 | `==` `!=` | left |
| 10 | `<` `>` `<=` `>=` | left |
| 11 | `<<` `>>` | left |
| 12 | `+` `-` | left |
| 13 | `*` `/` `%` | left |
| 14 | `++` `--` `!` `~` `+` `-` (unary) | right |
| 15 | `@` `remove` (prefix) | `remove` right (operand = suffix chain; containers & link areas only); `@` = primary + dot chain (`[]` / `++` / `--` apply after the read, §10.1; no bare `@@`) |
| 16 | `++` `--` `.` `..` `[]` `()` (postfix) | left |

`^` at level 7 is bitwise XOR **between two operands**. In operand position — at the head of a chain, where no left operand exists — the same token is the **activation anchor** (§13.3): `^x`, `^^x`. The position decides; there is no other `^` form.

<div style="page-break-after: always;"></div>

---

# 3. Basic types

| Type | Description |
|------|------|
| `int` | 64-bit signed integer |
| `float` | double-precision floating point |
| `bool` | boolean `true` / `false` |
| `string` | UTF-8 string |
| `bytes` | byte sequence (passive type, produced only by conversion functions) |
| `null` | null value |

## 3.1 int

64-bit signed integer, equivalent to C `long long`, range `[-9223372036854775808, 9223372036854775807]`.

```js
var x = 42, y = -1;
var hex = 0xFF;           // hexadecimal
var oct = 0o77;           // octal
var bin = 0b1010;         // binary
```

> `-9223372036854775808` (INT64_MIN) cannot be written directly (same as C/C++), the absolute-value part overflows. Use `-9223372036854775807 - 1` instead.

## 3.2 float

64-bit IEEE 754 double-precision floating point, equivalent to C `double`.

```js
var pi = 3.14;
var sci = 1e5;
var small = 1.5e-3;
```

## 3.3 bool

```js
var flag = true;
var off = false;
```

> bool is a distinct type: it cannot be compared with int (`true == 1` → TypeError) and cannot take part in bitwise operations (`true & true` → TypeError). Emphatically "bool is not int".

## 3.4 string / char literal

```js
var s = "hello";           // double quotes — a byte string; " inside must be escaped as \"
var esc = "line1\nline2";  // escape sequences
var c = 'A';               // single quotes — exactly one Unicode code point, evaluates to int (65)
var nl = '\n';             // escapes decode to a code point (10)
var raw = `raw \n "a" 'b'`;  // raw string — no escapes, may span lines
```

**string** (`"..."`): a byte string. Escape sequences: `\t` `\r` `\n` `\\` `\'` `\"` `\0` `\xNN`, where `\xNN` is the single byte 0xNN. A string containing a `'` needs no escape.

**char literal** (`'...'`): exactly one Unicode code point, evaluating to its `int` value — `'A'` = 65, `'é'` = 233, `'你'` = 20320, `'𝄞'` = 119070. The code point may be written directly as a UTF-8 character (validated) or as an escape; in a char literal `\xNN` means code point U+00NN (`'\xE9'` = 233, unlike the byte 0xE9 in a string). Empty (`''`), more than one code point, and invalid UTF-8 are compile errors. An unknown escape drops the backslash and keeps the byte that follows, the same byte-wise rule as in `"..."` (`'\q'` = 113); a backslash before a multi-byte character is not an escape but two characters, and a char literal is exactly one, so it is rejected.

**raw string** (`` `...` ``): characters inside the backticks are kept verbatim, no escape processing, may span multiple lines. Suited to regexes, embedded JSON, and text with many backslashes.

## 3.5 null

```js
var x;                 // defaults to null
$print(null);           // "null"
```

## 3.6 nan / inf

```js
var x = nan;           // IEEE 754 NaN (Not a Number)
var y = inf;           // IEEE 754 +Infinity
$print(nan == nan);     // false — NaN is not equal to itself
$print(inf == inf);     // true
$print(type(nan));      // "float"
$print(type(inf));      // "float"
```

- `nan`: IEEE NaN, not equal to itself (`nan != nan` is true), contaminates by propagation (`nan + 1` = `nan`)
- `inf`: IEEE positive infinity, `inf + 1` = `inf`, `inf > any finite number` is true
- `float("inf")` / `float("+inf")` / `float("-inf")` / `float("nan")`: explicit string conversion allowed
- inf/nan produced by overflow, such as `float("1e999")` → ConvError
- `string(inf)` → `"inf"`, `string(nan)` → `"nan"`, `float`↔`string` closes the loop

## 3.7 bytes

Byte sequence, a **passive type** — no literal syntax, produced only by conversion functions, used for passing between host APIs.

```js
var b = bytes("hello");          // raw copy
var b2 = bytes("你好", "utf-8"); // UTF-8 encoding
var s = string(b);               // raw copy back to string
var s2 = string(b2, "utf-8");    // UTF-8 decoding
$print(b);                       // bytes(5)
```

- Only `==` / `!=` byte-wise comparison is supported; every other operator → `TypeError`
- `[]` reads/writes a byte value (int 0-255); `+=` / `++` on an element → `TypeError` (§6.3)
- `type(b)` → `"bytes"`
- `bool(bytes())` → false (empty), `bool(bytes("x"))` → true (non-empty); a non-string argument → `TypeError`
- Supported encodings: `utf8` / `utf8bom` / `gbk` / `utf16` / `utf16le` / `utf16lebom` / `utf16be` / `utf16bebom` / `hex` / `base64`
- Case and separator words in an encoding name are arbitrary: the name is first folded to "alphanumerics only + lowercase" and then matched, so `UTF-8` / `utf8` / `utf_8` / `utf 8` are equivalent. Bare `utf16` = `utf16le` (no BOM)
- Unknown name → `ConvError`; the error reports the 3 nearest candidates plus every legal name

## 3.8 Truthiness rules

**Control flow** (`if`/`while`/`for`/`&&`/`||`/`!`/`?:`) accepts the following types:

| Type | truthy | falsy |
|------|--------|-------|
| `bool` | `true` | `false` |
| `int` | non-zero | `0` |
| `float` | non-zero | `0.0` |

`string`, `bytes`, `vec`, `map`, `lst`, `null` **cannot be used directly in control flow**; they need an explicit `bool()` conversion. The truthiness rules of `bool()`:

- non-empty string / bytes → true, empty → false
- non-empty vec / map / lst → true, empty container → false
- `null` → false

> Design intent: numeric `0`=falsy is a cross-language consensus, so it is supported directly. string/bytes truthiness is uniformly a non-emptiness test, with no semantic ambiguity. `cov_bool` never throws for the listed types (a link/import instance → `ConvError`).

## 3.9 Literal syntax

| Type | Examples |
|------|------|
| integer | `123` `0xFF` `0o77` `0b1010` |
| float | `3.14` `1e5` `1.5e-3` |
| string | `"hello"` `"esc\n"` `` `raw str` `` |
| char literal | `'A'` `'\n'` `'你'` (evaluates to int) |
| boolean | `true` `false` |
| null value | `null` |
| special float | `nan` `inf` |

Identifier: `[a-zA-Z_][a-zA-Z0-9_]*`, may not collide with a keyword.

<div style="page-break-after: always;"></div>

---

# 4. Container types

## 4.1 vec

Dynamic array, `[...]` or `vec[...]` literal, contiguous memory.

```js
var v = [1, 2, 3];           // default vec
v = vec[1, 2, 3];            // explicit vec
v[0] = 99;
$print(v[-1]);       // back element → 3
```

## 4.2 lst

Linked list, `lst[...]` literal, O(n) traversal and read/write at any position (avoid random indexing on large lst), for-each traversal.

```js
var l = lst[1, 2, 3];        // lst literal
l = lst([1, 2, 3]);          // vec → lst conversion
$print(l[0]);               // 1
var x; for (x : l) { $print(x); }
```

## 4.3 map

Key-value pairs, `map{}` literal. `{ }` is always a code block. A key must be a string; a non-string throws TypeError (including `null` and numbers — it will not be silently turned into `""`).

```js
var d = map{"key": "value", "n": 1};
d["new"] = 42;       // insert
$print(d.key);        // dot access → "value"
$print(d["key"]);     // index access → "value"
$print(d[null]);      // 2 — key count (§6.3)
```

## 4.4 fill syntax

`vec[...]`, `lst[...]` and bare `[...]` all support fill syntax:

```js
[0:5]           // five 0s (default vec)
vec[:5]         // five nulls (explicit vec)
lst[1:3]        // [1, 1, 1] (lst)
[1,2,3:3]       // [1, 2, 3, 3, 3] — fill suffix
```

- `[val:N]` — N copies of val
- `[:N]` — N copies of null
- `[..., last:N]` — take the last element as val, pad out to N copies
- The run-time count is bounded by `max_vecfill`; exceeding it throws `ResourceError`

<div style="page-break-after: always;"></div>

---

# 5. Type conversion matrix

## 5.1 Conversion functions

> **null default value**: every conversion function returns the type's default value for a null input (`int→0`, `float→0.0`, `string→""`, `bool→false`, `bytes→empty`, `vec/lst→[]`, `map→{}`). The same holds for argument-less calls (`int()`, `float()`, etc.).

```js
int(v)      // → int, failure ConvError. null→0. String accepts 0x/0o/0b prefixes (same as literal syntax)
float(v)    // → float, failure ConvError. null→0.0. String accepts JSON-like format + "inf"/"+inf"/"-inf"/"nan"
            //   inf/nan produced by overflow is refused (e.g. "1e999"→inf → ConvError)
            //   an explicit "inf"/"nan" string is allowed — intent is distinguished from accident
string(v)   // → string, failure ConvError. null→"". Basic type conversion; double goes through %.6f, trailing zeros trimmed but one digit kept (3.14→"3.14", 2.0→"2.0", 0.1→"0.1")
            //   for |v| < 5e-7 %.6f would print "0", so %g is used instead (1e-7→"1e-07"); the precision caps at 6 decimals, use the overloads below for more
            //   the following overloads are formatting features, not basic conversions:
string(int, base)   // int→string conversion in a base. base: 2/8/10/16. 2→0b, 8→0o, 16→0x prefix. 10 has no prefix.
string(double, prec) // double→string precision control. prec=0→integer (%.0f), prec>0→N decimals (%.*f), prec<0→N significant digits (%.*g). Use this overload when the format must be controlled (these three paths do not trim trailing zeros, they keep a fixed format).
string(fmt, args...)  // multiple args: the first is the format string (%1 %2 ...), returns the formatted result. %% emits a literal %
bool(v)     // → bool; never throws for the listed types (anything else, a link/import instance included, → ConvError)
bytes(v)           // → bytes, raw copy (v must be a string); null→empty bytes
bytes(v, enc)      // → bytes, encoding conversion (v must be a string)
string(b)          // → string, raw copy (b must be bytes)
string(b, enc)     // → string by encoding name (utf8/gbk decode; hex/base64 encode) (b must be bytes)
// enc supported encodings (name folding rule in §3.7; case and separator words arbitrary):
//   "utf8"          UTF-8
//   "utf8bom"       UTF-8 + BOM
//   "gbk"           GBK
//   "utf16"         UTF-16 LE (no BOM, same as "utf16le")
//   "utf16le"       UTF-16 LE
//   "utf16lebom"    UTF-16 LE + BOM
//   "utf16be"       UTF-16 BE
//   "utf16bebom"    UTF-16 BE + BOM
//   "hex"           hex encode/decode
//   "base64"        base64 encode/decode
vec(v)      // → vec, failure ConvError; null→empty vec
map(v)      // → map, failure ConvError; null→empty map
lst(v)      // → lst, failure ConvError; null→empty lst
```

- **Argument count**: `int`/`float`/`bool`/`vec`/`lst`/`type`/`env` take at most one argument; `bytes` at most two; `map` takes one argument or key/value pairs (`map(k, v, ...)`, the same shape as `map{...}` — a dangling key is an `ArgError`); `string`'s base/precision/encoding forms exactly two, and only its format form `string(fmt, args...)` is variadic. An extra argument is an `ArgError` and is not evaluated. A builtin call admits no spread — `type(v[])` is a `TypeError` (`spread [] is not a value`); `[]` belongs to a script def's arguments.

## 5.2 Conversion matrix

| Source \ Target | `int` | `float` | `bool` | `string` | `bytes` | `vec` | `map` | `lst` |
|-----------|-------|---------|--------|----------|---------|-------|-------|-------|
| **int** | itself | promote | ≠0 | to_string | TypeErr | [int] | ConvErr | [int] |
| **float** | truncate | itself | ≠0.0 | %.6f, trailing zeros trimmed, one digit kept | TypeErr | [float] | ConvErr | [float] |
| **bool** | 1/0 | 1.0/0.0 | itself | "true"/"false" | TypeErr | [bool] | ConvErr | [bool] |
| **string** | strict int | strict float | non-empty=T | itself | raw/enc | per-char | ConvErr | per-char |
| **bytes** | ConvErr | ConvErr | non-empty=T | raw/enc | TypeErr | ConvErr | ConvErr | ConvErr |
| **vec** | s1_recur | s1_recur | !empty() | int→UTF-8 / str→join | TypeErr | itself | ConvErr | copy |
| **map** | ConvErr | ConvErr | !empty() | ConvErr | TypeErr | ConvErr | itself | ConvErr |
| **lst** | s1_recur | s1_recur | !empty() | int→UTF-8 / str→join | TypeErr | copy | ConvErr | itself |
| **null** | 0 | 0.0 | false | "" | empty bytes | [] | {} | [] |

- **UTF-8 encode/decode**: string→vec/lst decodes the UTF-8 bytes into Unicode code point integers (`vec("你好")` → `[20320, 22909]`). vec/lst→string: all-int encodes each int as a code point into UTF-8 bytes (`string([20320, 22909])` → `"你好"`); all-string concatenates. An invalid UTF-8 sequence or an illegal code point → `ConvError`
- **bytes encode/decode**: `bytes(str)` raw copy, `bytes(str, enc)` encoding (hex/base64/GBK/UTF-8/UTF-16 and so on). `string(b)` raw copy, `string(b, enc)` conversion by encoding name (hex/base64 encode the bytes as text; utf8/GBK and so on decode them). The encoding-name folding rule is in §3.7; hex decoding is case-insensitive on input, encoding outputs lowercase
- **s1_recur**: when size==1, recursively convert the single element
- **cov_bool(string/bytes)**: non-empty = true, empty/null = false. Never throws
- **null default value**: `int(null)→0`, `float(null)→0.0`, `string(null)→""`, `bool(null)→false`, `bytes(null)→empty bytes`, `vec(null)→[]`, `map(null)→{}`, `lst(null)→[]`. Every argument-less conversion (`int()`, `float()` etc.) likewise returns the type's default value

## 5.3 type()

```js
type(42);        // "int"
type(3.14);      // "float"
type("hello");   // "string"
type(true);      // "bool"
type(bytes());   // "bytes"
type(null);      // "null"
type([1,2]);     // "vec"
type(lst[]);     // "lst"
type(map{});     // "map"
```

A value can also be an opaque **handle**, which only the engine and the host produce — a script holds one when it reads an `import`/`link` alias (§11.3) or an object a host extension handed over; a function is not one of them (reading one is refused just below). `type()` names the engine's own handle kinds:

| Value | `type()` |
|-------|----------|
| an import / link entity handle (a value like any other — §11.3) | `"import"` / `"link"` |
| a handle whose module registered a type name (`fwrap::bind`, see `api.md` §11.5) | that name, e.g. `"cv::Mat"` |
| an empty handle (one that holds no object) | `"null"` |

At most one argument: `type(a, b)` is an `ArgError` (and `b` is not evaluated); `type()` with no argument answers `"null"`, like any argument-less call. Any expression that *is a value* is a fine argument — `type(f())`, `type(a[0].b)` (a callable is refused, just below).

A callable is not a value — reading one is refused, `type()` included (`TypeError: function cannot be read as a value`) — so no call answers for one; reach it by calling (directly, through `@`, or by the name a table holds).

Everything the script layer has no name of its own for — an object a host handed over, or a value of a variant type it does not model (only a host can pass one in: a 32-bit float, an unsigned integer, a `std::vector<T>`) — is named by its link first: a handle whose module registered a type name answers that name, and only the rest reaches the host's type-naming callback (`engine::set_type_extend`); an empty answer, or no callback installed, gives `"unknown"`. A `null` value and an empty handle both answer `"null"`, so **empty reads as null, not as "unknown"**; `type()` never answers a null value itself. A link names handles only: a plain unmodeled value never consults one.

> `type`, `int`, `float`, `string`, `bool`, `bytes`, `vec`, `map`, `lst`, `env`, `here`, `eval`, `trap`, `yield` are all reserved words and cannot be used as a variable name, function name, parameter name, member name or `as` alias; a member whose key is a reserved word is reached with `obj["key"]`. `$xxx` extension function / static-definition names live in the host namespace and do not reserve `xxx` in scripts, but they must be identifier-shaped and cannot be a reserved word (registration refuses both).

<div style="page-break-after: always;"></div>

---

# 6. Variables and access

## 6.1 var declaration (optional initialiser supported)

```js
var x;               // declare x, initialised to null
var y = 42;          // declare and initialise
var a = 1, b, c = 3; // mixed: a=1, b=null, c=3
```

- `var` **forces a new variable in the current scope**; if the name already exists (variable/function/namespace) → `NameError`
- The initialiser expression is optional: no `=` → defaults to `null`; with `=` → the right-hand expression is evaluated and assigned
- In one `var` declaration each name independently decides whether it is initialised
- `for (var i = 0; ...)` and `for (var x : expr)` support the optional initialiser the same way

```js
var x;      // declaration (forced new, conflict checked), x = null
var y = 1;  // declare and initialise, equivalent to var y; y = 1; (but done in one operation)
```

### 6.1a typed var sugar (declaring with a type keyword)

The 8 type keywords can be used directly as declarations:

```js
int a;              // declare and initialise to the type default: 0
int a = 42;         // declare and initialise to the given value (type conversion)
float b = 3.14;     // float
string c = "hello"; // string
bool d = true;      // bool
bytes e;            // empty bytes
vec f;              // empty vec
map g;              // empty map
lst h;              // empty lst
```

**Type default values**:

| Type | Default |
|------|--------|
| `int` | `0` |
| `float` | `0.0` |
| `string` | `""` |
| `bool` | `false` |
| `bytes` | empty bytes |
| `vec` | `[]` (empty vec) |
| `map` | `{}` (empty map) |
| `lst` | `[]` (empty lst) |

**typed var in a for loop**:

```js
for (int i = 0; i < 10; ++i) {}    // C-style for loop
for (int i; i < 10; ++i) {}        // no initialiser (default 0)
for (int x : arr) {}               // for-each (default 0)
for (int i = 0, j = 1; ...) {}     // multiple declarations (same type)
```

- the initialised form desugars to `var` + a conversion call (`int a = 42;` → `var a = int(42)`); the bare form stores the type's default directly (`int a;` → the same value as `var a = int()`)
- a `var` declaration and a typed var declaration cannot be mixed: `var a, int b;` → syntax error
- the name-conflict rules are exactly those of `var`

- `x = 1` without `var`: assignment takes priority — walk the scope chain, found→assign; not found→`NameError`
- **Name conflict rules** (checked uniformly for `var`/`def`/`link`/`import`):

| Occupied first ↓ \ declared later → | `var x` | `def x` | `link "..." as x` | `x = 1` (assignment) |
|---------------------|---------|---------|-------------------|----------------|
| `var x` | NameError | NameError | NameError | OK (re-assignment) |
| `def x` | NameError | NameError | NameError | NameError |
| `link "..." as x` | NameError | NameError | NameError | OK (discards the instance) |

## 6.2 Assignment and compound assignment

`=` is an expression-level operator (precedence 2, right-associative); every assignment operator chains:

```js
x = 1;
a = b = 42;  // chained assignment: a = (b = 42)
a += b += 2; // compound assignment chains too: a += (b += 2)
x += 2;      // x = x + 2
x -= 3;      // x = x - 3
x *= 4;      // x = x * 4
x /= 2;      // x = x / 2
x %= 3;      // x = x % 3
x <<= 1;     // x = x << 1
x >>= 1;     // x = x >> 1
x &= 7;      // x = x & 7
x |= 8;      // x = x | 8
x ^= 3;      // x = x ^ 3
x += "!";    // x = x + "!"  (string concat)
v1 += v2;    // v1 = v1 + v2  (vec/lst concat)
m1 += m2;    // m1 = m1 + m2  (map merge, right overwrites)
```

**Assignment target**: must be a variable, a member access, an index expression or an `@()` dynamic path. The shape check is a **run-time** one (the lvalue check in the resolver, shared by `=` and the compound assignments): a literal, an arbitrary expression or a host constant folded out of `$name` reports `TypeError` at run time (see §6.4) — a slice is an ordinary target for `=` and only the compound forms refuse it; a name that is missing reports `NameError` (`Undefined: <name>`; on the `@()` path the same). A function binding is not assignable (`g = 5` reports `NameError: Cannot assign to function`; the compound form dies later, as `TypeError`, through the operand's own type check). An `import`/`link` alias is an ordinary value: assigning over it discards the instance and the value takes its place.

**Compound assignment semantics:**

- **The RHS evaluates first, then the target is resolved once**: in `x += f()` the call to `f()` runs before `x` is read, so whatever `f()` does to `x` is what the read sees (`x = 1`; `f()` sets it to 100 and returns 5 → `x` becomes 105). This is the C++17 order for `E1 op= E2` (P0145R3: the right operand is sequenced before the left), the same order `=` uses.
- **The target is resolved exactly once**: `a[f()] += v` calls `f()` once (the explicit `a[f()] = a[f()] + v` calls it twice) and writes back the slot it read.
- **Compound assignment (and `++`/`--`) on `[null]` (the append index) is a run-time `TypeError`**: its read is the size and its write is a push — not the same place, so it cannot be read-modified-written. Write it explicitly: `v[null] = 0; v[-1] += x;`.
- **A byte element and a slice take `=` only**: `s[0] += 1`, `++s[0]`, `v[1, 3] += [1, 2]` are run-time `TypeError`s — the byte is not a variant slot and the slice is not a single place. Write the explicit read-then-write: `s[0] = s[0] + 1; v[1, 3] = v[1, 3];`.

## 6.3 [] indexing

| Index | Semantics | Applicable types |
|------|------|---------|
| `0` | front element, read+write | vec / lst / string / bytes |
| `-1` | back element, read+write | vec / lst / string / bytes |
| `null` | read→`size()` / write→push_back (one byte on string/bytes) | read: vec / lst / string / bytes / map; write: vec / lst / string / bytes |
| `"key"` | dictionary key, read+write | map |

**Read / write / compound-assignment behaviour:**

| Type | Operation | `0` | `-1` | `null` | Any `[i]` |
|------|------|-----|------|--------|-----------|
| vec | read / write | ✅ | ✅ | read size / write push | ✅ |
| vec | compound assignment | ✅ | ✅ | ❌ run-time TypeError | ✅ |
| lst | read / write | ✅ front | ✅ back | read size / write push | ✅ O(n) |
| lst | compound assignment | ✅ | ✅ | ❌ run-time TypeError | ✅ O(n) |
| string / bytes | read | ✅ byte value | ✅ last byte | ✅ size (byte count) | ✅ |
| string / bytes | write | ✅ byte value | ✅ last byte | ✅ append one byte | ✅ |
| string / bytes | compound assignment | ❌ run-time TypeError | ❌ | ❌ | ❌ |
| map | read | — | — | ✅ size (key count) | ✅ string key only |
| map | write | — | — | ❌ run-time TypeError | ✅ string key only |

> **The `[null]` rule**: size semantics only at **the terminal of a chain + in a read position**, uniformly across vec/lst/string/bytes/map; a scalar parent value (`n[null]`, n being an int etc.) → `TypeError`. In a write position vec/lst/string/bytes append (one byte on a byte container), a map → `TypeError` without exception. A non-terminal `a[null].b` → `IndexError`; `remove a[null]` → `ConvError`.
>
> **A string / bytes element is its byte value (int 0-255), read and write alike**: the read gives the int, the write takes one. The value goes through the ordinary integer conversion, then the 0-255 write-back policy — wrap (`& 0xFF`) by default, an `OverflowError` under `overflow_check`. **The position is checked before the value**: `s[5] = 300` reports the `IndexError` under `overflow_check` (a `[null]` append has no position, so its value converts first). `+=` / `++` on a byte element is a run-time `TypeError` (a byte is not a variant slot): write the explicit `s[0] = s[0] + 1`. `remove` refuses a byte element too.
> A map key must be a string; a non-string (including `null` and numbers) → `TypeError` — it is not silently turned into `""`.
>
> **Evaluation order**: the index expression evaluates before the base is read, so whatever it does to the container is what the read sees (`v[f()]` runs `f()` first) — the same order an assignment target uses (§6.2).

## 6.4 Slicing `[from, to]` / `[from, to, step]`

A comma-separated index is a slice operation, `[from, to)` half-open, returning a new container of the same type. A slice is also an assignment target — see **Slice assignment** below.

```js
var v = [0, 1, 2, 3, 4, 5];
v[1, 4];         // [1, 2, 3]     — indices 1,2,3
v[0, 6, 2];      // [0, 2, 4]     — step 2
v[5, 1, -2];     // [5, 3]        — reverse, step -2
v[-3, -1];       // [3, 4]        — negative indices
v[2, null];      // [2, 3, 4, 5]  — null = size
v[3, 3];         // []            — empty range

var l = lst[10, 20, 30, 40];
l[1, 3];         // [20, 30]      — an lst slice returns an lst

"hello world"[0, 5];  // "hello"   — string slice
"hello"[3, 0, -1];    // "lle"     — string reversed

var o = map{"v": [1, 2, 3, 4]};
o.v[1, 3];       // [2, 3]        — a slice through a dot chain, `o["v"][1, 3]` alike
o.v[1, 3] = [9:2];  // the chain becomes the slice's base; a fill is constructed
```

| Semantics | Description |
|------|------|
| `from` / `to` | integer expressions, may be negative, may be `null` (=size) |
| `step` | defaults to 1, a negative step traverses in reverse |
| out of bounds | IndexError (no clamp) |
| step=0 | ArgError |
| return type | a new container of the same type (vec/lst/string/bytes), an rvalue |

```js
var a = [10, 20, 30];
$print(a[0]);       // 10
$print(a[-1]);      // 30
$print(a[null]);    // 3 — size

a[null] = 99;      // push_back → [10, 20, 30, 99]

"hello"[null];     // 5 — string length (byte count)
"hello"[0];        // 104 — the byte value; a string element is an int 0-255
"hello"[-1];       // 111 — last byte; [-2] is out of bounds (only -1 is back)
map{"k": 1}[null]; // 1 — map key count
var o = map{"arr": [1, 2], "s": "hi"};
o.arr[null];       // 2 — holds on a dot chain too
o.s[null];         // 2
o.s[-1];           // 105 — the byte `i`
```

**Slice assignment**

```js
var v = [0, 1, 2, 3, 4, 5];
v[1, 4] = [10, 20, 30];   // positions 1,2,3 become 10,20,30
v[0, 6, 2] = [9:3];       // a fill — a constructed operand, positions 0,2,4 become 9
v[5, 1, -2] = [50, 30];   // a reverse step gathers and scatters in the read's own order

var s = "hello";
s[1, 3] = "EL";           // same type, byte-count matched → "hELlo"
```

| Rule | Description |
|------|------|
| target | a linear container that already exists (vec/lst/string/bytes); an rvalue base → TypeError |
| operand | the **same container type**, scattered in the position order the read would produce (a negative step included); its element count must equal the position count. Anything else — a scalar included — is a TypeError, so a fill is written out: `v[1, 3] = [9:2]`, `l[1, 3] = lst([9:2])` |
| count | equal exactly, else ArgError (`[v: N]` with a matching N, or `[]` for an empty slice) |
| length | never changes: a slice write overwrites positions in place |
| operators | `=` only: `v[1, 3] += [1, 2]` and `remove v[1, 3]` are run-time TypeErrors |

> `[]` inside a dot chain accepts **literal** indices only (integer/string/null), so `o.s[0]` / `o.s[-1]` work while `o.s[i]` is illegal. The **comma form is the exception**: `o.v[1, 3]` is a slice whose base is the chain, and its bounds are full expressions.

> **Rule**: the `[null]` read/write split is stated once in §6.3 — a null is the size at the terminal of a read, and an append position (one byte on a byte container) only where the container supports it. `a[null].b` (non-terminal) → `IndexError`. `remove a[null]` → `ConvError` (a null index may not be removed), use `remove a[-1]` to drop the last element.
> 
> `[]` inside a dot chain accepts literals only (integer/string/null). A variable index `a[i]` is illegal in a dot chain — when the index must be computed at run time, build the path string first and access it through `@(path)` reflection. A standalone index `a[i]` (not in a dot chain) is not subject to this restriction, and a comma form (`o.v[1, 3]`) is a slice, not an index — its bounds may be any expression.




<div style="page-break-after: always;"></div>

---

# 7. Operators

## 7.1 Arithmetic

```js
a + b    // int/float addition / string concat / container concat (map merge)
a - b    // subtraction
a * b    // multiplication
a / b    // division (divide by zero → DivZeroError, INT64_MIN/-1 → DivOverflowError)
a % b    // modulo (int only, divide by zero → DivZeroError, INT64_MIN/-1 → DivOverflowError)
```

## 7.2 Comparison

```js
a == b   a != b
a < b    a > b    a <= b   a >= b
```

- int↔float are converted to a common type before comparing
- the same type compares directly with `==`/`!=` (vec/lst/map element-wise, bytes byte-wise); ordered comparison (`<` `>` `<=` `>=`) covers int/float/string only, other types → `TypeError`
- `null`: only `==`/`!=` are supported (`null == null` → true, against anything else `==`/`!=` → false/true, no exception is thrown) — no conversion happens in a comparison (`null == 0` / `null == ""` → false; it is the conversion functions that map null to the type's default value, §5.2); ordered comparison is not supported (`<` `>` `<=` `>=` throw `TypeError`)
- across types (including string↔number) comparison is impossible → `TypeError`

## 7.3 Logical

```js
a && b   // short-circuit: a falsy means b is not evaluated
a || b   // short-circuit: a truthy means b is not evaluated
!a       // logical not
```

## 7.4 Bitwise

```js
a & b    // bitwise and
a | b    // bitwise or
a ^ b    // bitwise xor
~a       // bitwise not
a << b   // left shift
a >> b   // right shift
```

`int` only. Non-int → `TypeError`. Shift out of range, or a negative value left-shifted → `ShiftError` (requires `overflow_check`).

## 7.5 Concatenation and merge + +=

```js
// string concat
"hello " + "world"  // "hello world"
x += "!"            // x = x + "!"  (string concat)

// array / list concat
var a = [1, 2];
var b = [3, 4];
var c = a + b;      // [1, 2, 3, 4] (new vec)
a += b;             // a = [1, 2, 3, 4] (in-place)

var l1 = lst[1, 2];
var l2 = lst[3, 4];
l1 += l2;           // l1 = lst[1, 2, 3, 4]

// map merge
var m1 = map{"a": 1};
var m2 = map{"b": 2};
var m3 = m1 + m2;   // map{"a": 1, "b": 2} (new map)
m1 += m2;           // m1 = map{"a": 1, "b": 2}
// duplicate key: the right side overwrites
m1 += map{"a": 99}; // m1 = map{"a": 99, "b": 2}
```

`+` / `+=` are allowed only between containers of the same type, otherwise `TypeError`. In a map merge the value of a duplicate key is overwritten by the right-hand side (rhs).

## 7.6 Ternary condition ?:

```js
var max = a > b ? a : b;
```

Short-circuit: a truthy condition evaluates only conseq, otherwise only altern.

## 7.7 Increment / decrement

```js
++x    // prefix, returns the new value
--x    // prefix, returns the new value
x++    // postfix, returns the old value
x--    // postfix, returns the old value
```

int only. Non-int → `TypeError`. Overflow → `OverflowError` (requires `overflow_check`).

**Evaluation order**: binary operators always evaluate left→right, and `++`/`--` write back to the variable immediately, so the behaviour is determined.

```js
var a;
a = 0; a++ + ++a;  // → 2  (post returns 0,a=1; pre returns 2,a=2; 0+2)
a = 0; ++a + a++;  // → 2  (pre returns 1,a=1; post returns 1,a=2; 1+1)
a = 0; a++ + a++;  // → 1  (post returns 0,a=1; post returns 1,a=2; 0+1)
a = 0; ++a + ++a;  // → 3  (pre returns 1,a=1; pre returns 2,a=2; 1+2)
```

> Unlike C/C++, applying `++`/`--` to the same variable several times inside one expression is **not** undefined behaviour.

## 7.8 Type checking rules

| Category | Operators | Operand requirements | Error |
|------|--------|-----------|------|
| arithmetic | `+` `-` `*` | int/float (int preferred, falls back to float) | `TypeError` |
| arithmetic | `/` | as above + divide-by-zero check | `TypeError` `DivZeroError` `DivOverflowError` |
| arithmetic | `%` | int only + divide-by-zero check | `TypeError` `DivZeroError` `DivOverflowError` |
| comparison | all | null special case / same type / int↔float; ordered comparison (`<` `>` `<=` `>=`) int/float/string only | `TypeError` |
| logical | `&&` `\|\|` `!` `?:` | bool / int / float (0 / 0.0 = falsy) | `TypeError` |
| bitwise | `&` `\|` `^` `~` | int only | `TypeError` |
| shift | `<<` `>>` | int only | `TypeError` |
| concatenation | `+` | string+string / vec+vec / lst+lst / map+map | `TypeError` |
| increment/decrement | `++` `--` | int only | `TypeError` |
| arithmetic compound | `+=` `-=` `*=` `/=` | as arithmetic (int/float); `+=` additionally supports string/vec/lst concat and map merge | as arithmetic |
| modulo compound | `%=` | int only + divide-by-zero check | `TypeError` `DivZeroError` `DivOverflowError` |
| shift compound | `<<=` `>>=` | int only | `TypeError` |
| bitwise compound | `&=` `\|=` `^=` | int only | `TypeError` |
| bytes comparison | `==` `!=` | bytes byte-wise comparison of the same type | `TypeError` |
| bytes otherwise | every other operator | — | `TypeError` |

<div style="page-break-after: always;"></div>

---

# 8. Statements

## 8.1 if / else

```js
if (x > 0) {
    $print("positive\n");
} else if (x < 0) {
    $print("negative\n");
} else {
    $print("zero\n");
}
```

## 8.2 for

```js
var i;
for (i = 0; i < 10; ++i) {
    $print("%1\n", i);
}
for (var j = 0; j < 5; ++j) {  // var in init — j scoped to loop
    $print("%1\n", j);
}
for (;;) { break; }    // infinite loop (empty condition = true)
```

The loop pushes a frame implicitly; a `var` declared inside the loop does not leak to the enclosing scope. After each iteration the body's temporary variables are cleared by the iteration cleanup.

## 8.3 for-each

```js
var v;
for (v : arr) { $print("%1\n", v); }           // assign to an existing variable
for (var v : arr) { $print("%1\n", v); }       // var declaration — v scoped to loop
for (var kv : m) { $print("%1: %2\n", kv.key, kv.value); }  // map → {key, value}
```

Only vec / lst / map are iterable.

## 8.4 while

```js
while (n > 0) {
    n = n - 1;
}
```

## 8.5 switch

```js
switch (x) {
    case 1:
        $print("one\n");
        break;
    case 2:
        $print("two\n");
        break;
    default:
        $print("?\n");
}
```

There is no fall-through; every case carries its own break semantics. An explicit `break` inside a case is equivalent to the switch's return — it exits the switch only and does not propagate to an enclosing loop. When a switch is nested in a loop, a `break` inside a case does not exit the outer loop.

## 8.6 break / continue / return

```js
break;         // exit the innermost loop or switch
continue;      // jump to the next loop iteration
return;        // returns null
return 1;      // returns a value
```

> Inside a switch, `break` is equivalent to the switch's return; inside a loop it exits the innermost loop. When a switch is nested in a loop, neither penetrates the other.

## 8.7 try / catch / throw

```js
try {
    throw "error";
} catch (e) {
    $print("%1: %2\n", e.what, e.info);  // "RuntimeError: error"
}
```

- `throw expr` → `RuntimeError`, `e = map{"what": "RuntimeError", "info": cov_string(expr)}` (the info is always a string: `throw 42` gives `"42"`). **The throw-container exception**: a map cannot be converted to a string (`cov_string`) → `ConvError` is actually thrown; a vec/lst converts by the UTF-8 rule (§5.2 — all-int encodes code points, all-string concatenates) and throws `RuntimeError` as usual, and only a mixed or invalid sequence → `ConvError`
- an exception penetrates `def` boundaries and travels up the call stack
- an uncaught exception terminates the script, prints the call stack automatically, and does not crash the host
- **Stack-variable semantics & `remove`**: variables, functions, and `import`/`link` bindings follow stack-scope lifetimes and cannot be removed (`remove` on a variable, function, or module/link alias throws `TypeError`). `remove` applies only to container elements (`vec`/`lst`/`map`) and `link` area instances/namespaces (`remove link.area_inst`). Use block scoping (`{ ... }`) to bound the lifetime of local variables, `def`, `import`, and `link` aliases.

## 8.8 Exception type table

| Type | Source |
|------|------|
| `RuntimeError` | `throw expr` |
| `NameError` | undefined variable, var↔namespace conflict |
| `TypeError` | `.` on a non-map, `[i]` on a non-container, comparison of mismatched types, etc. |
| `ConvError` | a type conversion failed |
| `DivZeroError` | `/` `%` with a zero divisor |
| `DivOverflowError` | INT64_MIN / -1 and INT64_MIN % -1 |
| `OverflowError` | integer arithmetic overflow |
| `ShiftError` | shift count out of range, or a negative value left-shifted (both under `overflow_check`) |
| `IndexError` | vec/lst/string/bytes index out of bounds |
| `KeyError` | `m["key"]` with the key absent, or a middle segment of a dot chain absent (the chain's last key reads null, §13.2) |
| `ArgError` | a parameter with no default is missing, or a builtin was given more arguments than its form takes (`env(a, b)`, `type(a, b)`, `vec(1, 2)`, `string(1, 16, 3)`); the extra argument is never evaluated |
| `ImportError` | a script module failed to import: not found / circular or self import / unreadable or corrupt payload |
| `LinkError` | a link (dynamic module) failed: not found / circular or self link / the loader refused it (`Cannot link: <path>`, with the loader's text appended when the failure came from the loader) |
| `ContextError` | a call the current context does not allow: the fwrap call face outside a walk, or a registration the entry point does not take |
| `StackError` | call frames exceeded `max_stack` |
| `ResourceError` | a resource limit — raised when a fill exceeds `max_vecfill` |
| `MemoryError` | allocation failure (the `bad_alloc` / `length_error` thrown by `bytes`, translated by the engine into a script-catchable error) |
| `ParseError` | syntax/lexical error — at compile time, or thrown at run time by `eval` / an indirect call (catchable) |
| `VersionError` | the .axp version tag does not match the engine |
| `NativeError` | a wrapped C++ native exception (resource errors are not in this class, see above) |
| `NavError` | reverse navigation past the entity tree depth |
| `InterruptedError` | the host stopped the run (`set_interrupt()` or any hook returning `false`; uncatchable by script `try/catch`) |
| `YieldError` | the yield service (§9.4): a `yield()` during module init, or one past `engine_config::yield_nest` (both thrown into the script, catchable; the latter reads `nested yield`), or a delivery refused or ended by the service (`no main fiber` / `yield full` / `expired` / `cleared` / `not executed` / `nested yield` uncaught) — those travel inside the delivery's own future, not into the script |

<div style="page-break-after: always;"></div>

---

# 9. Function definitions + extension functions

## 9.0 Static definitions $name (host-registered constants)

The host registers **compile-time constants** through `engine::set_define(name, variant)`. `$name` without parentheses reads one; the parse stage folds it straight into a literal node, so the `.axp` is self-contained with zero run-time table lookups:

```js
$print($PI);                  // 3.14159 — folded at compile time (the host must have registered $PI and $print)
var r = $cfg_max + 1;         // usable anywhere in an expression (same rules as a literal)
$cfg_list[0];                 // indexing works
$cfg_map["k"];                // map indexing works
var m = $cfg_map; m.k;        // dot member access needs a variable first ($name is a value, not a name)
```

Rules:

- **The `$` namespace is shared**: a static definition and an extension function exclude each other (registering the same name returns false) — a `$name` has exactly one meaning
- **Deterministic lookup**: `$name` without parentheses consults the definition table only, and a miss is a compile error (`undefined static definition`) in the normal compile path (inside `eval` / `@` the tables are unknown at parse time, so the miss is a run-time `NameError`); if the name is an extension function it is still a compile error but the message is `extension function cannot be read as value` (the name exists, it just cannot be read as a value); with parentheses `$name()` consults the extension function table only
- **Value type unrestricted**: any variant type may be registered (containers included); serialisation is the host's responsibility
- **Reflection**: `@("$name")` without parentheses consults the definition table at run time (fast path); unregistered → NameError, registered as an extension → TypeError (callable but not readable, same as `@("$print")`)
- deletion (`del_define`) does not affect an already compiled .axp (the value was folded into the product)

The host may pre-register version constants, which a script can read directly:

```js
$vtype;   // extension support set (same as engine::config().vtype)
$etype;   // engine version string
```

## 9.1 Extension function examples (host registration required)

The following extension functions are **examples**; the base engine does not provide them. The host registers them as needed through `engine::set_extend(name, handler)`. Calling one that is not registered is a compile error in the normal compile path (§2.1).

**Assuming the host registered `$print` (output to stdout)**:

```js
$print("hello");                  // direct output
$print("%1 + %2 = %3", 1, 2, 3); // formatted (1-based)
$print(42);                       // int → "42"
$print(true);                     // bool → "true"
$print(null);                     // null → "null"
$print([1, 2]);                   // vec → vec(2)
$print(map{"x": 1});             // map → map(1)
```

- one argument: output directly; a container shows its type tag + size
- multiple arguments: the first is the format string, `%1` `%2` ... correspond to the arguments that follow
- `%%` emits a literal `%`
- if you need the formatted string returned (rather than output), use `string(fmt, args...)`

**Assuming the host registered `$tojs` (to JSON) and `$input` (read stdin)**:

```js
var v = [1, 2, [3, 4]];
$print("v: %1\n", $tojs(v));

var name = $input();
$print("Hello, %1!\n", name);
```

**Assuming the host registered `$datetime` (current local time)**:

```js
var t = $datetime();
$print("now: %1-%2-%3 %4:%5:%6", t.year, t.month, t.day, t.h, t.m, t.s);
```

The returned map's fields: `year`, `month` (1-12), `day` (1-31), `h` (0-23), `m` (0-59), `s` (0-59), `ms` (0-999), `us` (0-999999).

## 9.2 def

```js
def add(a, b = 1) {
    return a + b;
}
add(3);     // 4
add(3, 2);  // 5

// closure
def outer() {
    var x = 10;
    def inner() { return x; }
    return inner();
}
```

- a parameter with no default that is not supplied → `ArgError`
- **Argument evaluation semantics (the call order)**: the argument expressions are evaluated left to right (so the side-effect order is determined), the callee's path expressions run after them, and the callee's address is taken last — nothing runs script code between that and the invoke, so an argument that discards the callee's owner (`m.f(m = null)`) fails cleanly while the callee path resolves. The value of a variable argument is read **once every argument expression has been evaluated** — an assignment/rewrite of an earlier variable argument by a later argument expression is visible to the callee. In `f(x, x = 5)` the `x` is passed as `5`; in `f(count, next_count())` the `count` is passed as its post-call value. Script functions and link native functions behave identically
- **a callable is not a value**: any copy of one is refused by the type itself (`TypeError: function cannot be read as a value`) — a binding, a container, an expression handed to a call, a script def's parameter, and `type()`'s argument alike; call it instead (directly, through `@`, or by the name it is held under). The one channel open is **by reference, not by copy**: a `$`/link native receives a bare-name argument as a slot pointer and takes a callable that way
- a call target that is a **value expression** evaluating to a non-callable → `NameError: not a function: <type>` (`type()` spells the type); a call that **finds no function** → `NameError: Undefined function: <name>`. A dot-chain call whose name exists as **data** says `not a function: <type>` instead; a bare-name call is function-only and keeps `Undefined function`
- tail call optimisation (TCO): when `return f(args)` has `f` as the current function's name, the current frame is reused automatically — no new frame, no depth limit (does not apply when the name is locally shadowed, see §9.2.1)
- indirect calls use the `@` prefix syntax, see §10
- Functions follow stack-scope lifetimes and cannot be removed (`remove funcName` throws `TypeError`)

### 9.2.1 Tail recursion

The engine supports TCO deterministically. The parser detects the `return <function name>(args)` pattern and emits a tail-call node; the walker rewrites the parameter values in place and re-executes the function body — no new frame, no growth of the call stack.

```js
def countdown(n) {
    if (n <= 0) { return 0; }
    return countdown(n - 1);   // tail call — no new frame
}
countdown(50000);  // OK, no stack overflow

// tail-recursive fib
def fib_tail(n, a, b) {
    if (n <= 1) { return b; }
    return fib_tail(n - 1, b, a + b);  // tail call
}
```

Constraints:
- mutual-recursion TCO is not supported
- a tail call in a loop body is optimised as well: `return f(args)` inside `while`/`for` emits a tail-call node, frame reuse targets the function frame (nested block frames do not interfere), and the return exits the loop
- when the tail call sits inside a nested statement (`if`/`while` branch): the **function frame** is reused, not the top frame
- when the function name is locally shadowed (`var f` / a parameter `f`) it is not a self tail call: `return f(args)` resolves through the current binding — if it binds to something callable it is called, if not the error is `NameError` (the same as a statement-form `f(args)`)

### 9.2.2 Argument expansion `expr[]`

In a function call, `expr[]` spreads a container into separate arguments. **Allowed only in the last argument position**.

- **vec / lst**: spread in order, filling position by position
- **map**: matched to parameter names by key name

```js
def add3(a, b, c) { return a + b + c; }

var v = [1, 2, 3];
add3(v[]);              // → add3(1, 2, 3)
add3([10, 20, 30][]);   // → add3(10, 20, 30) (the spread must be the last argument)

var lst_v = lst[4, 5, 6];
add3(lst_v[]);        // → add3(4, 5, 6)

// map[]: matches parameters by key name
def display(name, age) {
    $print("%1 is %2\n", name, age);
}
display(map{"age": 30, "name": "Alice"}[]);  // → name="Alice", age=30

// map[] together with defaults: override only the parameters you need
def greet(who, times) { return who + "x" + string(times); }
greet("?", map{"times": 3}[]);  // who="?" (positional), times=3 (map)
```

Constraints:
- `[]` must follow an argument expression, and must be the last argument (otherwise a parse error)
- more spread elements than parameters → the extra elements are silently ignored
- zero matching spread elements → `ArgError`
- spreading a non-vec/lst/map type → `TypeError`

## 9.3 here — source position constant

`here()` returns a **compile-time constant**: the source position of the call site itself, fixed at the parse stage, zero run-time cost. It is **the only compile-time feature in the language layer** — `$xxx` extension functions are run-time table lookups, so a handler cannot obtain compile-time information such as the source position.

```js
var p = here();             // {row: 12, col: 9, ofst: 254, file: "/abs/path/script.axc"}
p["row"]                    // 1-based line number
p["col"]                    // 1-based column number
p["ofst"]                   // 0-based byte offset
p["file"]                   // absolute path of the source file; empty string when there is no file context
```

- function form only, `here()`; a bare `here` is a syntax error (reserved word)
- the position is that of the `here()` itself: written in a function body → the body's line; written at a call site → the call site's line
- `file` is a compile-time absolute path (`conver_std_path`); an imported module carries its own file path; with a directory context only (passing home_dir straight to `exec(src, dir)`) the directory path is returned
- `row`/`col` count characters (a tab indent counts as 1 character, not a visual column)
- typical uses: script-level asserts / logging / custom exceptions that carry their own call-site position

```js
def assert(cond, mesg, pos) {
    if (!(cond)) throw "AssertError: " + mesg + " @ " + pos.file + ":" + string(pos.row) + ":" + string(pos.col);
}
assert(x > 10, "x too small: " + string(x), here());   // on failure it reports the assert call site
```

## 9.3b trap — explicit breakpoint instrumentation

`trap()` is breakpoint instrumentation: a call wakes the host's execution hook (`set_hook`), carrying the call-site position and optional argument data. **With no host hook it is a no-op** (one atomic null check, the script runs normally) — instrumented production code has zero impact. With no hook it **evaluates no expression at all** (zero side effects).

```js
trap();              // info = {here: position map} (the same {row, col, ofst, file} as here())
trap(args_expr);     // one argument: evaluated and passed as args, fires unconditionally
trap(cond_expr, args_expr);  // two arguments: a falsy cond_expr skips it (args_expr is not evaluated); truthy fires, info = {here, args: <args_expr>}
```

- function form only, `trap()` / `trap(args_expr)` / `trap(cond_expr, args_expr)`; a bare `trap` is a syntax error (reserved word)
- at most 2 arguments (more than 2 is a compile-time error); the `here` key is always present, the `args` key only when there is an argument
- with two arguments the first is the condition (`to_bool_strict`); falsy skips and does not evaluate the second expression
- every firing calls the host hook event (not limited by the checkpoint interval); a host hook returning false → the execution is interrupted (`InterruptedError`, uncatchable)
- typical uses: breakpoint debugging, conditional breakpoints, gathering run-time data on a hot path (combined with the host's `hook_info::wkdt` read-only execution view for frames/variables/module data, see Appendix B "Execution hook"; the engine-side mechanism is in `doc/scpt/design.md` §4.9b)

## 9.4 yield — the service point

`yield()` **is yield** — the same concept as a coroutine language's yield, with one difference: what it yields to is the **C++ layer (the host)**, not a scheduler. At the yield point the script pauses, the host gets a bounded window to run the calls it queued (`engine::yield` / an `fwrap::currying` handle, `api.md` §3.2b), and control then returns to the next statement. Host code can otherwise only run after a whole `exec()`/`call()` has finished — with a yield point the script voluntarily lends out its execution for a while. It is the **only** place a delivery can run: between two `yield()` calls the script is ordinary sequential code and nothing can be inserted into it.

What runs in that window is **script, not arbitrary C++**: every delivery is a call to a root-scope `def`, executed exactly like a normal call. The mechanism serves the interaction in the other direction — the C++ layer's other native threads hand calls to the script's timeline: their requests are held in a queue, and they run only when the script itself yields.

Because a time window keeps servicing arrivals, `yield(n)` doubles as the script's **sleep** — sleep `n` ms: the script spends the window waiting, and the host's queued call requests are serviced during the wait instead of being blocked by it. The window elapses in full whether or not a delivery ever arrives — with nothing queued it is a plain sleep, so the sleep length does not depend on the host using the delivery mechanism at all.

```js
yield();           // drain the pending deliveries, return at once
yield(ms);         // resident window: drain, then wait for arrivals until ms elapses
yield(ms, maxcnt); // also return early once maxcnt deliveries have been serviced
```

- the value returned is the number of deliveries serviced in this call (a serviced call that failed still counts — its error went to its own future)
- `(0, 0)` is a non-blocking single pass, `(0, n)` stops at n; with `ms > 0` arrivals during the window are serviced, an empty queue sleeps until the deadline and `n` short-circuits; **past the deadline no new delivery is taken and the in-flight one runs to completion**; a window beyond a year is clamped to a year — a value that large can only mean "until interrupted"
- a serviced call runs like a root call: it sees root variables and modules, **not** the caller's locals or execution position; `max_stack` is its own root budget, and hook events and interrupts keep firing during it (the host's watchdog covers serviced calls)
- **during module init** (an `import`/`link` body) `yield()` throws a script-level `YieldError` — init runs before the engine's service point exists
- **inside a serviced call** `yield()` is allowed and services the queue from there — the Qt `processEvents` pattern: the caller's stack stays and other handlers run above it. `engine_config::yield_nest` caps the levels, the outermost yield counting as one (default 64; 0 = unlimited); a `yield()` past the cap raises a script-level `YieldError` (`nested yield`), which the serviced call may catch — if it does not, that call ends with the `YieldError` in its delivery's future, the main script unaffected. Each level keeps its own window, `maxcnt` and return count
- an interrupt behaves as everywhere else: it wakes the wait, no value is produced, and the run comes back as `InterruptedError`; queued deliveries settle as `InterruptedError` too (the hook's reject reason, when there is one, is the value)

<div style="page-break-after: always;"></div>

---

# 10. Reflection

Indirect operations on variables/functions/container elements that **already exist**: read, write, remove, call. `@` is the language's **pointer substitute**: the string is parsed into an object — an *object alias*, a reference to an existing object. In `@name` / `@(expr)` the result of evaluating `name`/`expr` must be a `string`, used to determine the target at run time.

In a declaration position (`var`/`def`/`import as`/`link as`) `@` is **forbidden**; the name must be fixed at compile time.

- **`@var`**: `var` must be an already defined variable whose value is a `string`. Its value is then used as the target name.
- **`@(expr)`**: the result of evaluating `expr` must be a `string`. Any run-time expression is accepted.
- The string must be a **legal identifier** (simple name) or a **path string** (containing `.` / `[N]`, such as `"a.b[0]"`; an activation anchor may head the path — `"^x"`, `"^^x"`, `"^m.a"` — §13.3) — the string is an **object alias**: it denotes an existing object for read / write / remove / call. Anything that is not a name or chain — an expression, a call, a slice — denotes no object and is refused (`NameError`, `reflection is not a legal name or chain: <string>`); evaluating a source string is `eval`'s job, not `@`'s.
- non-string → `TypeError` (`Indirect load expects string, got <type>` on read, `Indirect load: variable did not evaluate to a string` on write, `remove @ expects string, got <type>` on remove), while the **call port reports `NameError`**: `Indirect call: expected function name string, got <type>` — an empty string included (`got string`; at the other three ports it goes through and fails later, at the path parse: `RuntimeError: Cannot parse path`); target does not exist → `NameError` (a non-name/chain string is refused by the same layer: `NameError: reflection is not a legal name or chain: <string>`; the call position words it `Indirect call: invalid path '<string>'`).

## 10.1 Value reflection `@`

Indirect operations on variables/functions/container elements that **already exist**: read, write, remove, call. The implementation and the opcodes name these *indirect* (`O_ILOAD`, `O_ICALL`); in the sources the same mechanism also shows up as `reflection_*` (`reflection_is_chain` / `check_reflection_chain`) and in the user-visible error `reflection is not a legal name or chain`.

```js
var x = "y";
var y = 42;

// read / write / compound / inc-dec / remove
$print(@x);       // 42 (reads y)
@x = 5;          // writes y
@x += 1;         // y += 1
++@x;            // increment
var m = map{"k": 1};
remove @("m.k"); // remove map key "k" from m → true

// call — the string may contain . for namespace navigation
var fn = "f";
@fn();           // calls f()
var fn2 = "math.abs";
@fn2(-5);        // call with a path → 5

// @(expr) accepts any expression
@("arr[0]") = 99;           // a path string containing an index
@(fn)();                    // call indirectly through an expression
```

A function name is just a string — to refer to a function indirectly, store its name as a string value and call through `@`:

```js
def add(a, b) { return a + b; }
def mul(a, b) { return a * b; }

var ops = map{"+": "add", "*": "mul"};   // a function name is just a string
var op = ops["+"];
$print(@op(3, 4));   // → 7  (calls add)

op = ops["*"];
$print(@op(3, 4));   // → 12 (calls mul)
```

**Extension functions**: a name string starting with `$` is a reference to an extension function, and `@` consults the extend table directly (fast path, no re-parsing of source). Extension functions must be registered by the host through `engine::set_extend()`; the base engine has no extensions at all:

```js
@("$print")("hello");        // calls $print (the host must have registered it)
var n = "$print";
@(n)("computed name");       // a string from an expression works the same
```

The constraints match those of extension functions: callable but not readable (a `@("$print")` without parentheses → TypeError); the name string is not checked at compile time, and an unregistered one → NameError at run time.

**Constraints**:

- a bare dot chain after `@` is not read as a name: `@a.b` evaluates the chain and uses its **value** as the target name, exactly like `@(a.b)`. Calling through a literal dot chain is the compile error (`@a.b(...)` → "@ requires a simple variable name, not a dot chain"); use a variable or `@(expr)`
- `@` takes the dot chain as its name expression, but `[]` / `++` / `--` apply to the resolved object: `@name[0]` ≡ `(@name)[0]` (write into the variable the name denotes) and `@n++` increments that variable — not `@(name[0])` / `@(n++)`
- an indirect call does not trigger TCO (self-recursion cannot be determined at compile time)
- a link module reads and writes script variables through `iload` (see §12.4, the fwrap interface)
- `for-each`, `catch` and function parameters do not take `@` (they are fixed syntaxes that introduce new names)
- **avoid modifying the target name string through `@` inside a loop**: if the loop body changes the variable a `@i` depends on, the loop-variable binding becomes uncontrollable, much like a `goto` (the grammar does not forbid it, but it is strongly discouraged).

## 10.2 Code reflection eval

`eval(str)` executes a string as code — code-level reflection, complementing `@` (name-level): `@` operates on names that already exist, eval creates new code. Together they compose recursive reflection: code can be stored in a map, rewritten by a script, executed, and during execution distributed again through `@`.

```js
eval("1+1;");                    // 2 — the last statement's value
eval("return 42;");              // 42 — return short-circuits
eval("var t = 10; t * 2;");      // 20 — several statements, returns the last value
eval("");                        // null
```

- **function form**, `eval` is a reserved word: `eval(str)` or `eval(str, map)`
- `str` is any expression; its run-time value must be a string
- the optional second argument `map` supplies **named parameters**: the key names become names usable inside the code
- a third argument is an `ArgError`; `import`/`link` inside `eval` are allowed and follow block-scope lifetime (released when the `eval` block finishes)

```js
eval("a + b;", map{"a": 1, "b": 2});    // 3
var a = 100;
eval("a;", map{"a": 1});                // 1 — the parameter shadows the outer same-named variable
```

- **Scope**: the code reads the activation it was called in and that callable's definition chain (the same rule as an ordinary name), and can write through to outer variables of the same name; it does not see the caller's caller. `var`/`def` declarations are valid only inside this code block and disappear when it finishes

```js
var x = 10;
eval("x + 1;");                 // 11 — reads the outer variable
eval("x = 99; x;");             // 99 — writes through to the outer variable, x becomes 99
eval("def g(a) { return a; } g(1);");  // 1 — the def is valid only for this execution
```

- **Multi-layer eval**: the code may assemble a new string and execute that in turn (recursive reflection)

```js
var s = "1+1;";
eval("return eval(s) * 2;");    // 4
var gen = "var t = \"3*3;\"; return eval(t) + 1;";
eval(gen);                      // 10 — generated code generates code
```

- **Errors**: a syntax error in the string → `ParseError`, catchable by try/catch, with the message `eval: syntax error at <row:col>: <msg>` (the position is inside the eval string, and only the first error is reported, no cascade); a run-time error inside the code follows the existing exception path
- **Combined with `@`**: inside an eval string `@` can distribute dynamically (`eval("return @(fn)(21);")`)
- **TCO**: self-recursion of a named function defined inside eval code is tail-recursive as usual; eval itself does not take part in tail recursion
- **`here()`**: inside an eval string it returns the position within the string (`file` is empty); pass the call-site position explicitly as a named parameter: `eval(str, map{"pos": here()})` (do not name the key `here` — inside eval code it is a reserved word, readable only via `@("here")`)

<div style="page-break-after: always;"></div>

---

# 11. import + scope + env

## 11.1 import

```js
import "math.axc" as math;    // source
import "math.axp" as math;    // compiled product
```

- `as NAME` is mandatory; omitting it is a syntax error
- allowed at module top level and inside blocks/functions/`eval` (non-root bindings are released when their enclosing block exits)
- alias conflict (a var/def/link/import of the same name already in this module) → `NameError`
- importing the same module several times in one module (under different aliases) is legal: the defs are shared, the data is isolated
- the body runs on the first execution; later ones skip execution and copy the initial state directly
- an optional compile-time embed (`compile(data, home_dir, opt)` with `opt.embed = true`): imports are resolved and inlined recursively at parse time (absolute paths looked up directly / the `"."` rule = the module's own directory), key = `"@"+sha256(absolute path+content)[0:16]`; in embed mode link/env() are compile errors, an import that cannot be resolved is a compile error, a circular import is a compile error, and an imported .axp must have an empty unresolved-dependency list. The product is self-contained
- Import aliases follow stack-scope lifetimes and cannot be removed (`remove aliasName` throws `TypeError`); use block scoping (`{ import ... }`) or overwrite the slot (`aliasName = null`) to release an import instance early
- across modules a variable may only be read and written, not created or removed
- **multiple engines in parallel**: several engines in one process (in parallel across threads) may import the same module at once — parsing is shared, instances are isolated; once every module instance has been released, importing again re-parses (hot reload, so new content on disk takes effect)

**import as a class pattern**: `as` is the instantiation, the module is the class. The module body runs once as a template, and every `as` gets an independent module instance. You can write an `init()` method and any other member methods:

```js
// point.axc
var px = 0;            // a module body variable = an instance member (kept in the module's persistent data)
var py = 0;

def init(x, y) {       // the "constructor" — assignments go to the module variables declared with var
    px = x;
    py = y;
}
def len() {
    return px * px + py * py;
}
```

```js
// use
import "point.axc" as p1;
import "point.axc" as p2;
p1.init(3, 4);         // px=3, py=4 in module p1
p2.init(5, 6);         // px=5, py=6 in module p2
$print(p1.len());       // 25
$print(p2.len());       // 61 — the data is isolated
```

**Instances can live in containers**: a container holds copied instances the same way a binding does — every handoff copies (a call argument, a return, a container literal or element, `@("alias")`) — so a container of copies is an **array of objects**. Read an element out into a binding to use it (a container element does not carry a dot chain in place):

```js
var ps = [p1, p2];     // two independent instances
var q = ps[0];         // read one out — q is a full object: members and methods
q.init(1, 1);          // methods run against the copy's own store
```

## 11.2 Namespace access

```js
import "math.axc" as math;
math.add(1, 2);       // calls math's add

b.ex.size(v);
```

## 11.3 Scope rules

- **Variable lookup**: the current activation's frames → the declaration frames of the enclosing callables (a function-call frame is a boundary: the walk continues at the frame that callable was declared in, never at the caller's frames) → the entity's persistent m_store. Block/loop/catch/eval frames are transparent; the fallback is the running callable's own module. The activation anchor `^` (§13.3) moves the start of this lookup to the declaring activation — the non-destructive route to a shadowed outer name (nothing is deleted, the local shadow stays)
- **Module isolation**: different import/link aliases create independent modules whose variables do not connect
- **Alias values**: an import/link `as` alias is an ordinary value — a bare read (`var x = alias`) copies the instance, an assignment over it (`alias = v`) discards the instance and the value takes its place, and every hand-off — a call argument, a return, a container literal or element, `@("alias")` — copies the same way. The copy belongs to wherever it lands: bound to a variable or a parameter, `..` from the copy resolves in the module that holds that binding; a copy that never lands (a temporary) has no parent. The copy is independent of the original — its own store and sub-module instances — so later overwriting or exiting the scope of the original does not touch it. link additionally shields dot writes (`alias.x = v` → `TypeError`); dot writes on an import are allowed (they go into the import entity's `m_store`) — a write that lands on a nested alias slot discards that handle and puts the value in its place
- **Frames**: only block / function call / eval / try / for / while / for-each push a new frame implicitly, and popping them rolls back (scope_frame RAII). A module's top level has no frame — `var` writes straight into the entity's persistent m_store
- **dot chains across modules**: a positional dot (`.` / `..` / `::`) makes the chain's **terminal key** resolve in the target entity only — intermediate segments still walk the running activation's definition chain first, which is what lets `.m.k` find the frame's `m` (module value-semantics isolation) — and that holds for a **call** too: `.g()` / `::g()` reach that entity's function even when the frame declares a same-named `def` or variable, which only an unqualified `g()` sees

## 11.4 env

```js
env([".", "/usr/lib/alexis"]);   // set the current module's search paths
var paths = ["./mods"];
env(paths);                       // a variable works too
env(lst[".", "/usr/lib/alexis"]); // a lst of strings is accepted as well
var saved = env();                // no argument: read the list back (a vec) — env(saved) restores it later
```

The argument is one `env(…)` call wide: at most one argument (`ArgError` otherwise), either a `vec` or a `lst` whose elements are all strings — anything else, a non-container or a non-string element, is a `TypeError` and the module's list is left as it was (the replacement is built aside and committed whole). An **empty string** entry is a `ConvError`. An entry that does not exist is kept as written (no canonicalization), and the POSIX root `/` stays as written too (it canonicalizes to an empty string). `env()` reads back only the module's **own** layer: the host's `set_search_paths` list and the CWD fallback are not in it, so a round trip restores exactly what the script set. **Which layer a write lands in**: a call at a module's top level writes the template, so every instance created afterwards starts with that list; a call inside a function/method writes only that instance's list.

Path resolution (run time): an absolute path is looked up directly → the current module's env list in order (**before any `env()` call the list holds the module's own directory as an absolute path** — the root module's is its home directory, and a module leads with its own directory so nested imports resolve next to it; `env(vec)`/`env(lst)` replaces the list, `env([])` empties it, `env()` with no argument returns the list as a `vec` without touching it, so `var saved = env(); …; env(saved);` round-trips) → the list the host set through `engine::set_search_paths` → an unconditional fallback to the process CWD. The module's own directory is the only implicit base; there is no other fallback. Paths that exist are canonicalized (realpath: symlinks resolved, `..`/`.` normalized) — different spellings of one file share a single module instance; a path that does not exist yet is kept as written. A host that wants sandbox isolation should restrict the search paths.

## 11.5 embed

`compile(data, home_dir, opt)` (with `opt.embed = true`) compiles a **pure .axc project** (the main script plus its tree of relative imports) into **a single self-contained .axp**: every reachable module is resolved recursively at compile time and inlined (the module ASTs go into the inner `modules` table, import nodes are rewritten to `@key`, key = the first 16 characters of `sha256(absolute path+content)`). The product can be copied to any machine and `exec`'d directly, with zero file dependencies and zero path resolution at run time.

Usage constraints (in embed mode violating one is a compile error):

- **import paths**: absolute, or relative to **the directory of the importing module file** (the `"."` rule). env is not consulted, search paths are not consulted, there is no CWD fallback — if it cannot be resolved it is a compile error
- **link is forbidden** (a dlopen'd shared library cannot be packed)
- **env() is forbidden** (embedding has nothing to do with env; env is a run-time mechanism)
- **circular imports are forbidden** (A→B→A is a compile error; the same module reached by several paths inside the DAG is legal and is embedded once)
- **importing an already compiled .axp**: its `imports`/`links` dependency lists must be empty (otherwise it is an error) — only a self-contained .axp produced by an embed compile can itself be embedded

```js
// project: main.axc + mods/a.axc + mods/b.axc (a imports b)
// compile (C++ host):
//   compile_options opt; opt.compress = true; opt.embed = true;
//   bytes bin = eng->compile(bytes_view(main_src), main_dir, opt);
// product: bin is self-contained; written to disk as .axp it runs on any machine (no source tree needed)
```

<div style="page-break-after: always;"></div>

---

# 12. link + library authoring

## 12.1 link syntax

```js
link "mylib" as mylib;     // dlopen → dlsym("alexis_script_load"), the engine guesses the platform suffix
```

- `as NAME` is mandatory; allowed at top level, inside functions, and inside `{}` blocks (block-scoped bindings are released on block exit; normal compilation collects `link` dependencies across all scopes, while in `embed` mode `link` is a compile error)
- alias conflict (a var/def/link/import of the same name already in the current block) → `NameError`
- `remove aliasName` throws `TypeError` — link instances follow scope lifetime and are released automatically when their enclosing block/module exits; they may be linked again in a sibling or subsequent scope
- **multiple engines in parallel**: several engines (in parallel across threads) may link the same library at once — the dlopen handle is shared, the template/instance is per-engine and independent; the image is loaded once per process generation of engines, and only reloaded (a fresh dlopen picking up the new file) after the process's last engine is destroyed
- the four link ABI functions (all `void (*)(fwrap&)`, all optional):
  - `alexis_script_load` — whole-link initialisation (once per engine's link, builds the template; the dlopen itself is shared process-wide)
  - `alexis_script_create` — instance initialisation (a fresh area per instance; if absent the template is copied)
  - `alexis_script_release` — instance destruction (releases the instance's resources)
  - `alexis_script_unload` — whole-link destruction (once per engine's link, when its last instance is released; the image itself is unloaded later, at the process's last engine's death)
  - the lifecycle is a determined sequence: `load → create×N → release×N → unload`
- **objects and instances**: the template's wrapped objects reach each instance by copy — a copyable `make()` type deep-copies, a non-copyable one arrives empty (a null handle, no crash). Build per-instance objects in `alexis_script_create`, or share with `make_ref()` (single-threaded, so sharing is safe; its copies point at the same object). A script-level copy of an instance (`var b2 = b`) clones the instance's store and runs `create` over it again, so `create` must accept an already-populated store and its data must be copyable (or ref-held)
- inside a callback, register functions by calling `args.bind("name", callback)`
- linking the same library several times (under different aliases) gives independent instances that share the module; the image stays loaded until the process's last engine is destroyed
- **link has its own data block**: C++ bind functions can operate on it through `args.load/store/remove`
- **the script layer may not touch a link's data block**: `mylib.x` reaches only the functions the link registered

## 12.2 Built-in modules

| .so | Functions |
|-----|------|
| `base.so` | **mt**: `abs` `sqrt` `pow` `min` `max` `ceil` `floor` `round` `sin` `cos` `tan` `log` `log2` `log10` `exp` `pi` `e`<br>**ex**: `find` `keys` `values` `has` `size` (read-only); `insert` `remove` `sort` `reverse` `merge` (modify in place, arguments are passed as views)<br>**st**: `trim` `upper` `lower` `replace` `startswith` `endswith` `repeat` `split` `join`<br>**sys**: `exec` `sleep`<br>**fs**: `mkdir` `rmfile` `rmdir` `mvfile` (static); `open(name, path, mode)` `info(name, path)` (factories, they create an area instance) |
|  `test_store.so` | `set` `get` `has` `del` `read_parent` `call_script` `raise_error` `throw_native` `write_arg` (writable view) — area: `sub.echo()` |

> **Merge principle**: pure-function modules (math, algo) can be merged into a single .so. A stateful module can be mixed into the same .so through the area object-binding pattern (`wrap<T>/unwrap<T>`) — the C++ object's lifetime is managed by `anyptr`, so a separate .so is not needed.

### 12.2.1 Sub-scope (area)

area has two meanings:

**1. Static function grouping** — `bind(_name, _func, _area)` registers a function into a named sub-scope:

```cpp
args.bind("echo", fn_echo, "sub");   // area "sub"
args.bind("abs", fn_abs, "mt");      // area "mt"
```

```js
ts.sub.echo(42);
b.mt.abs(-5);
```

**2. Dynamic area instances** — `wrap<T>()` binds a C++ object plus methods to an area at run time, giving class-instance isolation:

```cpp
// inside a factory function:
args.wrap<alx::file>(f, name, {
    {"read", fn_read},
    {"write", fn_write},
    {"close", fn_close},
});
```

Inside `wrap<T>`: `anyptr_ex<T>::make(f)` → `store(name, anyptr)` → `bind(method, func, name)`. The area name = the data key.

```js
// script side
link "base" as b;
b.fs.open("x", "/path", "r");  // creates area "x", binds a file object
b.x.read();                     // area "x" → fn_read → unwrap<file>()
b.x.close();
b.fs.info("y", "/path");       // creates area "y", binds a file_info object
b.y.name();
```

- an area nests one level only (`link.area.func`)
- an area instance's methods obtain the C++ object automatically through `unwrap<T>()`, with no manual pointer handling
- re-init: call `args.remove(name)` before `wrap` to clear the old object; otherwise a repeated area name returns `false` and destroys the passed object (does not throw)
- teardown: the `anyptr` destructor deletes the C++ object automatically, so no `alexis_script_release` is needed
- reflection `@` needs `@(string)` to call an area function indirectly
- **Alias values**: an `import`/`link` `as` alias is an ordinary value — a bare read copies the instance and an assignment over it discards it (`alias += 1` reads the copy and dies in the operand's type check). link additionally shields dot writes (`alias.x = v` → `TypeError`); dot writes on import are allowed. A link's internal data is completely invisible to a script — unreadable, unwritable, undeletable. Native code can reach it through `iload`; the restriction applies to the script layer only
- `remove` rules:
  - `remove link.area_instance` → ✅ allowed (destroys the area instance, runs the anyptr destructor)
  - `remove link.area_namespace` → ✅ allowed (removes the whole area registration)
  - `remove link.func` → ❌ TypeError (a callable is not an object, removal forbidden)
  - `remove link.area.func` → ❌ TypeError (a callable is not an object, removal forbidden)
  - `remove link.data_var` → ❌ TypeError (link data is shielded from scripts — any depth, same as reading / writing)
  - reading `link.data_var` / writing `link.data_var = val` → ❌ TypeError (link data is shielded from scripts, elements and nested keys at any depth alike: `link.data[0]`, `link.data.k`, direct / `@()` / nav forms)
  - writing an existing area native, `link.area.func = val` → ❌ NameError (`Cannot assign to function: <name>`) — the native table holds the registration, not a writable slot; a missing key still says `Undefined`
- `@` reflection behaves exactly like the direct syntax: `remove @("b.x")` ≡ `remove b.x`

## 12.3 Writing a new link library

```cpp
// link/mystr.cpp
#include "ascript.h"
#include "astring.h"
using namespace alx::script;

static void fn_upper(fwrap& args) {
    if (args.size() == 0 || !args[0].is<std::string>()) { args.freturn(); return; }
    std::string s = args[0].to<std::string>();
    for (auto& c : s) c = static_cast<char>(toupper(c));
    args.freturn(s);
}

extern "C" void alexis_script_load(fwrap& args) {
    args.bind("upper", fn_upper);
}
```

```js
// in a script
link "mystr" as str;
str.upper("hi");  // "HI"
```

Build the module as a shared library that links the engine (`alxscpt`). Its entry points are `extern "C"` and, on Windows, must be exported with `__declspec(dllexport)` (the samples below show the entry points as plain `extern "C"`; a Windows build adds the export macro to each). Where the module and its dependencies have to live is a deployment decision, not an engine one — see `notice.md`, "Link module deployment".

## 12.4 The fwrap interface

| Method | Description |
|------|------|
| `args.size()` | argument count |
| `args[i].to<T>()` | the i-th argument — a **writable view** (a variable argument writes back to the caller; out of range throws `IndexError`; invalidated by `fw.call()` invoking back into the script, after which it must not be used) |
| `args.freturn(v)` | set the return value; with no argument it returns null |
| `args.load("x")` | read a link private variable → `variant*` (simple name) |
| `args.store("y", val)` | create a link private variable (`const&` copies; `&&` moves — a non-copyable object is moved to keep it alive); a name already present throws `NameError` — `remove` it first to replace |
| `args.remove("z")` | delete a link private variable |
| `args.iload("key")` | unified dot-chain access → `variant*` (copy-free, readable and writable; a bare-name miss returns `nullptr` — the promise covers the resolved outcome, so a `.` path whose intermediate step does not resolve still reports that step's error) |
| `args.call(func, args_vec)` | call: `string` → iload resolution → call_able → execute; `anyptr<call_able>` → execute directly |
| `args.bind("name", func)` | register a native in the call's data scope; false when the name is already bound |
| `args.bind("name", func, "area")` | register into the area, created empty when absent; false on a bound name or an area name holding anything but an area |
| `args.bind("area", obj, methods)` | create the area carrying the object (`anyptr&&`) and its `std::map` of methods; create-only, returns `false` without moving `obj` on an empty or taken name (unlike `wrap<T>`, which consumes the passed pointer either way) |
| `args.raise(val[, type])` | throw a script exception |
| `args.object()` | the `anyptr*` stored for the current area — area natives only |
| `args.unwrap<T>()` | `anyptr_ex<T>::as(*object())` — type-safe access to the C++ object (area natives only, like `object()`) |
| `args.wrap<T>(ptr, "area", {{"m1", fn1}, ...})` | `bind("area", anyptr_ex<T>::make(ptr), methods)` — creates the area; false on a taken name; the handle consumes the object either way |
| `args.currying("f")` | mint a cross-thread delivery handle (`fwrap::callback*`) naming a def — **the caller owns it and deletes it** before the engine dies; `cb->call(vec[, pri, expiry, delay])` queues a delivery serviced at the script's `yield()` (`api.md` §3.2b), the name resolved late; the priority and `cb->drop(pri, maxcnt)`'s threshold are clamped to `yield_rsvprio`; an entry point has no engine to name (`ContextError`) |

> **Pointer validity (one contract)**: everything this interface hands back — the `args[i]` view, an `iload`/`load` slot, the `m_area` behind `object()`/`unwrap<T>()` — dies the moment script code runs again: a `fw.call()` back into the script, a run that fails during execution (the walk tears mid-op), or an explicit `reset()` invalidates them all, after which they must not be touched. The delivery handle from `currying()` is the one deliberate exception: it belongs to the caller, so it stays valid across calls and runs until the caller deletes it — which must happen before the engine dies. `object()`/`unwrap<T>()` are for area natives only — outside an area dispatch (an extend handler, a `bind` with no `_area`) there is nothing to hand back and the call throws `ContextError`, as it does from an entry point.

> **The `iload` path**: a simple name → data_store (`O_ILOAD` → `resolve_dot`).

> **What extend and link can use**: fwrap is designed for link modules as a whole (`bind`/`area`/`object`/`wrap`/`load`/`store` are all link concepts). An extension function handler borrows the same interface but has **no private domain** — its `m_store` points at the current module's root store. Inside an extend the data plane must **use `iload` only** (reflection semantics, with the full scope/frame machinery, and there is always an active walker during a call); `load`/`store`/`remove` consult the root store directly and bypass scope and `var` declaration checks — they cannot see frame variables, and a write goes straight into the module's root table, so this is misuse and is forbidden. A link's load/unload callbacks (no active walker, `iload` unusable) are the legitimate setting for `load`/`store`.

## 12.5 The C++ object wrapping pattern

`anyptr` + `wrap<T>/unwrap<T>` binds a C++ object to an area instance for class isolation. The engine manages the lifetime automatically; no manual `alexis_script_release` is needed.

### 12.5.1 Basic pattern

```cpp
// link/base/filesys.cpp — wrapping alx::file
#include "afile.h"
#include "ascript.h"
using namespace alx;
using namespace alx::script;

// method function — obtains the C++ object through unwrap<T>()
static void fn_read(fwrap& args) {
    alx::file* f = args.unwrap<alx::file>();
    if (!f) args.raise("file: not initialized");
    bytes b = f->read(0, uint_64(-1));
    args.freturn(std::string((const char*)b.data(), b.size()));
}

static void fn_write(fwrap& args) {
    alx::file* f = args.unwrap<alx::file>();
    if (!f) args.raise("file: not initialized");
    const std::string& data = args[0].to<std::string>();
    args.freturn(f->write(data.data(), data.size()));
}

static void fn_close(fwrap& args) {
    alx::file* f = args.unwrap<alx::file>();
    if (f) f->close();
}

// factory function — creates an area instance at run time
static void fn_open(fwrap& args) {
    std::string name = args[0].to<std::string>();
    std::string path = args[1].to<std::string>();

    alx::file* f = new alx::file();
    f->open(file_info(path), alx::file::READ);

    args.remove(name);  // clear the old object on re-init
    args.wrap<alx::file>(f, name, {
        {"read", fn_read},
        {"write", fn_write},
        {"close", fn_close},
    });
    args.freturn(true);
}

// load: register the factory function only, store no object
extern "C" void alexis_script_load(fwrap& args) {
    args.bind("open", fn_open, "fs");
}
// no alexis_script_release needed — the anyptr destructor deletes automatically
```

### 12.5.2 anyptr type erasure

`anyptr` (`aanyptr.h`): holds a `void*` + a deleter + a copier, and calls the deleter automatically on destruction.

`anyptr_ex<T>` provides type-safe access:
- `make(T*)` → `anyptr` (automatic SFINAE: a copyable type gets a copier, a `noncopyable` subclass does not)
- `as(const anyptr&)` → `T*` (checks the registered type id — the same `T` yields the same id across translation units — returns `nullptr` on failure)

### 12.5.3 Non-copyable types

`alx::file` derives from `noncopyable`, and `anyptr_ex<T>::make()` picks the copier-less version automatically. `store(&&)` uses move semantics to avoid a copy losing the object pointer.

### 12.5.4 Script side

```js
link "base" as b;
b.fs.open("f1", "data.txt", "r");  // creates area "f1"
b.fs.open("f2", "log.txt", "w");   // creates area "f2" (a different instance, isolated data)
b.f1.read();                        // reads data.txt
b.f2.write("hello");               // writes log.txt
b.f1.close();
b.f2.close();
```
> **The same pattern for import**: `def init(...)` / `def uninit()` are the conventional function names, and `uninit` is never called automatically — an import object is reclaimed wholesale by the engine, so no manual release is needed.

<div style="page-break-after: always;"></div>

---

# 13. dot chains

A dot chain is the unified access model. An ordinary dot (`a.b.c`) is the subset whose nav segment is empty. A positional dot (`..a.b.(c.d)`) is split in two by the `.(...)` bridge: the nav segment walks the entity tree, and inside the bridge data access happens.

Chapter 6 covered `var` declarations, assignment and `[]` indexing. Chapters 11–12 covered `import` and `link` — `import` creates a sub-**module**, `link` mounts a native library under a module. The root script is itself a module too. Modules form a tree:

## 13.1 The module tree

```text
[root script]
 ├── import "math.axc" as math    // sub-module
 │    └── import "util.axc" as util   // grandchild module
 ├── link "base" as base       // link library (not a module, a namespace under the module)
 └── import "geom.axc" as geom    // another sub-module
```

Each **module** (the entity an import creates) owns an independent scope (variables, functions, sub-modules, link references). A link is mounted under a module and provides native functions and area namespaces, but it is not a module — it cannot contain sub-modules or a variable scope. The root module is the destination of `::`, the parent module that of `..`.

> In the implementation a module is called an **entity** (a module instance). This text uses "module" throughout.

## 13.2 dot chains

`a.b.c` is flattened into a chain at the expression level. The lookup order for each key segment is:

1. **Variable**: the definition-chain lookup of §11.3 — the current activation's frames → the declaration frames of the enclosing callables → the current module's m_store
2. **Sub-module**: a direct `import` / `link` child of the current module
3. **through a link**: its sub-data cannot be read — `TypeError` (a link alias itself is an ordinary value; see §11.3)

Member names after `.` are identifiers only. A key that is a reserved word or not an identifier is reached with a bracket segment inside the chain: `lib.ex["remove"](x)`, `m["if"]`. The first segment after an alias — a link's root function or area name — must itself be an identifier, so hosts register those names accordingly; only segments after it may be arbitrary strings.

### Data access

If a key resolves to a variable and that variable is a container (map/vec/lst), the following keys go through data access:

```js
var d = map{"a": map{"b": 42}};
d.a.b              // 42 — "d" is a variable (map), the following keys take data
d.a.b = 99;        // write
d.a.newKey = 88;   // the chain's last key does not exist → created
```

- read: the chain's last key absent → returns `null`
- write: only the **last** key of the chain may be absent → created automatically; a missing segment anywhere in the middle → `KeyError`
- **Named-element constraint**: an element in the middle of a chain must be **named** — a variable or a navigation token (`.`/`..`/`::`). A computed value (a temporary such as a function call result) does not support `.` cascading; use `[]` indexing:

```js
def f() { return map{"a": 42}; }
f().a              // not supported
f()["a"]           // 42 — a computed value takes [] for access
var x = f();
x.a                // 42 — store it in a variable first, then the variable chain works
```

### Module navigation

If a key finds no same-named variable in the current module's scope chain, the sub-modules are checked:

```js
import "math.axc" as math;
math.add(1, 2);    // "math" is not a variable → enter sub-module math → call its function add
```

- **Variable shadowing**: if the current frame has a `var math`, the variable wins and the sub-module `math` is unreachable
- a dot chain can only **drill down** into a direct sub-module; it cannot go up or jump to the root — those use a positional dot (§13.3)

### Function calls

`a.b(args)` looks for the function `a` in the current module → failing that, it checks the link module → `NameError`. `a.b.f(args)` first locates `a.b` (a module or a variable), then looks for the function `f` in the target module.

- on a **dot-chain** call, a name that exists but is **not callable** reports `not a function: <type>` (an element of a container included); a name that **does not exist** reports `Undefined function: <name>` — on a qualified call it also says whether the name is a frame local of the caller or lives in the caller's module store. A **bare-name** call looks up functions only, so a data name there is `Undefined function`; a link/area store entry that is not callable keeps `Undefined function` too (its native lookup is an action branch, not the shared table)

### Mixed dot+index

`.` and `[]` nest arbitrarily:

```js
var obj = map{"arr": [10, 20]};
obj.arr[0]          // dot → index: take obj's key "arr" (a vec), then [0] to get 10

var m = map{"a": map{"b": [1, 2, 3]}};
m.a.b[1]            // map → map → vec[1] → 2
m.a.b[null] = 99;   // dot + null write → push_back (vec/lst only, §6.3)
m.a.b[null];        // read → 4 (size; string/map hold the same way)
```

## 13.3 Positional dot

A dot chain prefixed with `..` / `::` / `.` states its starting point explicitly. The chain resolves through the entity tree and reaches ordinary members at its end: a variable, a function and a container's elements all read, write or call without any bridge (`.math.mv` → 7, `.bm.a`, `.bv[0]`, `.math.add(1, 2)`, `..f(5)`); a link's functions are callable the same way, while its data stays opaque (§12.2). The `.(...)` bridge is an explicit **terminal** re-entry: inside the bridge, resolution starts from whatever the segment in front located (`.bm.(a)` reads the map's key `a`).

| Prefix | Meaning | Example |
|------|------|------|
| `.`  | lock onto the current entity | `.a.b` (current → sub-entity a → variable b) |
| `..` | the parent entity (stackable, usable mid-chain) | `..x`, `a..b`, `....x` |
| `::` | the root entity (chain start only) | `::x`, `::a.b.(c)` |

```text
.x               → current entity → x
.a.b             → current → sub-entity a → sub-entity b or variable b
.a.(b)           → current → a → bridge: look up b from there (the bridge is chain-terminal, nothing follows it)

..x              → parent entity → x
..f(args)        → parent entity function call (no bridge)
....x            → two levels up → x

::x              → root entity → x
::a.b.(c)        → root → sub a → sub b → bridge: look up c from there
```

The root entity's base = the script's directory (with `exec(file_path)` the home_dir is the script's directory; `::`/`..` root navigation does not depend on CWD).

### `..` mid-chain

```text
a..b             → enter sub-module a → back to the parent level → find sibling module b
a....b           → enter a → two levels up → find b
```

### The activation anchor `^`

`^` heads a chain and moves the start of the **name lookup** from the running activation to the activation the current callable was declared in. It is not entity navigation: the names after it resolve by the ordinary definition-chain rule from that point outward (the enclosing blocks of the declaration site → the parent activation → … → the module store).

```js
def outer() {
    var x = 1;
    def inner() {
        var x = 2;
        ^x;          // 1 — the declaring activation's x; the local shadow is skipped
        ^x = 9;      // writes the parent slot; inner's own x stays 2
        ^x += 1;     // compound write, same target rule
        ^^x;         // the grandparent activation
        ^m.a;        // the parent activation's m, then the value chain .a
        ^g();        // call a function declared in the parent activation
    }
    return inner();
}
```

- **The unit is the activation, not the frame**: block / loop / catch / eval frames do not count a level; `^^` is the parent's parent. Each `^` is one activation.
- **Chain head only, followed by a name**: `^..x`, `^.x`, `^(...)` are compile errors, and `^` cannot appear inside a chain (between two operands it is XOR, §2.2).
- **The parent activation must exist**: at the module top level, or inside a function declared at module top level, `^` raises `NavError: ^ exceeds activation depth` — it does not silently fall back to the module store. When the parent activation exists but the name is not on that chain, the ordinary lookup continues outward and ends in the module store.
- **Ownership is unchanged**: `remove ^x` throws `TypeError` (variables cannot be removed); `remove ^m.a` removes the element — content, not a slot.
- **`@` shares the grammar**: `@("^x")`, `@("^" + name)` — the path string is parsed by the same parser, so there is no second door.
- **Not a nav prefix**: `^` does not open a `.(...)` bridge (that needs `.` / `..` / `::`) — `^x.(a)` is a compile error, not only a `^` immediately followed by `.(`.

### The `.(...)` bridge

The part in front of the bridge is the nav segment (navigation tokens and names); the bridge re-enters resolution from what that segment located, so a value's own keys and elements become reachable (`.bm.(a)`, `.bv.([0])`) and the bridge target takes assignment and `remove` (`.bm.(a) = 99`, `remove .bd.(x)`).

**A bridge must carry a nav prefix and is chain-terminal**: the chain in front of `.(` must start with `.` / `..` / `::` — `..a.(b)`, `::x.(b)` are legal; `a.(b)` (bridging straight off an ordinary name) is a compile error (use `a.b` for ordinary member access), and a bare `.(b)` with no prefix is not a bridge at all — it parses as a call form and dies at run time with `NameError: empty function name`. Nothing may follow the bridge, a call included: `.a.(f)(args)` is a parse error — call through the chain directly (`.a.f(args)`), and chained bridges (`.a.(b).(c)`) are refused the same way.

> A bridge is not enforced by the grammar — the unbridged chain reads, calls and writes just as well; the bridge states the re-entry from the located value explicitly.

```text
..a.b.c.(d.e)    → nav segment: parent→entity a→entity b→entity c → bridge: the dot chain d.e starting from c
..a.b.c.(x[0])    → same nav segment → bridge: find var x starting from c, then [0] to get the element
```

- `.(...)` accepts literals only (a string key / an int_64 index / null); expressions are not supported
- `.(...)` appears at the chain's tail only; an empty `()` is a no-op (the chain's value passes through)
- the segment before the bridge may land on a value; bridging into a non-container → `TypeError`; a container located there takes reads, writes and `remove` inside the bridge

### Constraints

- `..` and `.` are never adjacent (`...` is illegal)
- `::` may not appear mid-chain
- `..` may be repeated (`....` = two levels up)
- `[]` on a positional chain works exactly as on an ordinary chain (`::math.mvv[0]`, `.bv[0]`)
- **`[]` inside a dot chain accepts literals only** (integer, string, null, including `-N` constant folding) — a variable index in a chain (`d.a[i]`) is a compile error; when the index must be computed at run time, build the path by string concatenation first and access it through `@(path)` reflection. A bare `v[i]` is an ordinary index expression (not part of a chain) and takes any index. The **comma form is the exception**: `o.v[1, 3]` builds a slice whose base is the chain, and its bounds may be any expression
- across modules, a **variable**: an existing variable may be read and written, not created or removed (the import module rule)
- across modules, a **container value**: after a bridge the container's keys are reachable
- `..` beyond the tree depth → `NavError`
- **Alias values**: an import/link `as` alias is an ordinary value — a bare read copies the instance and an assignment over it discards it. link additionally shields dot writes, and a link's sub-data stays opaque at any depth. See §11.3 and §13.4 for the link remove rules

> `@` is only effective at the chain's head (see §10). For cross-module reflection use the combination: `var fn = ..cb; @(".." + fn)(args);`.

## 13.4 remove

`remove` is a right-associative prefix expression at the same level as `@` — both are consumed by the same suffix-parsing layer, so it binds **tighter** than `!` / `~` / `+` / `-` (`remove -x` is a syntax error). It returns `bool`: `true` if an entry was removed, `false` if the target key/index was absent (a silent no-op). Its operand is a suffix expression, so `remove a[0]` is `remove (a[0])`.

### Scope bindings cannot be removed

Variables, functions (`def`), and `import`/`link` aliases follow **stack-scope lifetimes** and cannot be removed:

```js
remove x;          // TypeError: remove target must be a container element or link area
remove func_name;  // TypeError
remove alias;      // TypeError
remove ^x;         // TypeError
remove @("x");     // TypeError
```

- `remove` only accepts a **container element** (`map` / `vec` / `lst`, via `m.k`, `c[i]`, `.m.k`, `^m.k`, `@("m.k")`) or a **`link` area instance / namespace** (`remove b.inst`, `remove b.fs`).
- Any other target — a variable, a function, an import/link alias, a literal, a call result, a slice, a string/bytes element — reports `TypeError` at run time.
- To bound the lifetime of local bindings (`var`, `def`, `import`, `link`), use block scoping (`{ ... }`); to drop a value held by a variable early, overwrite it (`x = null;`).
- **Resource removal is exempt from frame and cross-module slot rules**: removing a link's area instance or namespace destroys a host object rather than removing a slot, so it is allowed wherever the path reaches it from (a frame or another module).

### Container element removal

`remove c[key]` / `remove m.key` — the full index range is supported; a missing key or out-of-bounds index silently returns `false`.

| Type | Index | Behaviour | Cost |
|------|------|------|------|
| map | key present | erase → `true` | O(log n) |
| map | key absent | no-op → `false` | O(log n) |
| vec | `0 ~ size-1` / `-1` | remove the element, shift the rest → `true` | O(n) |
| vec | out of bounds / empty vec | no-op → `false` | O(1) |
| lst | `0 ~ size-1` / `-1` | remove the node → `true` | O(n) |
| lst | out of bounds / empty lst | no-op → `false` | O(1) |
| non-container (incl. string/bytes) | any | TypeError | — |

> A `null` index is not legal (`remove a[null]` → `ConvError`), use `remove a[-1]` to drop the last element. Removing from a temporary index expression (`remove f()[0]`) throws `TypeError` (`Cannot remove from temporary index`).

### link/area remove rules

An import/link `as` alias is an **ordinary value** — a bare read (`var x = alias`) copies the instance, an assignment over it discards it, and every hand-off — a call argument, a return, a container literal or element, `@("alias")` — copies the same way. The copy belongs to wherever it lands: bound to a variable or a parameter, `..` from the copy resolves in the module that holds that binding; a copy that never lands (a temporary) has no parent. The copy is independent of the original — its own store and sub-module instances — so later overwriting or exiting the scope of the original does not touch it. link additionally shields dot writes (`alias.x = v` → `TypeError`); dot writes on an import are allowed (they go into the import entity's `m_store`) — a write that lands on a nested alias slot discards that handle and puts the value in its place.

A link module's internal data is **completely shielded** from a script. An area instance/namespace (mounted under a link, holding the host object's anyptr) **may be removed** — removing it destroys the host object (anyptr destructor → the host object is deleted); **functions (callables) and data variables may not be removed**. Once an instance/namespace has been removed, a script touching that path again throws.

| Target | Syntax | Behaviour |
|------|------|------|
| area instance | `remove b.inst` / `remove @("b.inst")` | ✅ removal allowed (anyptr destructor → host object destroyed) |
| area namespace | `remove b.fs` | ✅ removal allowed (same as an instance) |
| link/area function | `remove ts.set` / `remove b.fs.open` | ❌ TypeError (a callable is not an object, removal forbidden) |
| link data variable | `remove ts.data_x` | ❌ TypeError (link data is shielded, at any depth) |
| positional dot | `remove .ts.data_x` | ❌ TypeError (same as an ordinary dot) |
| @ reflection | `remove @("ts.data_x")` | ❌ TypeError (@ matches the direct syntax) |

> **`@` and the direct syntax have exactly the same semantics**: `remove @("b.x")` ≡ `remove b.x`. `@` is only indirect addressing; it does not change what the operation means.
>
> **native interop**: none of the script-layer restrictions above apply to native code. C++ functions of different link modules can reach each other's data through `iload`/`remove`; the data shielding applies to the script layer only.


<div style="page-break-after: always;"></div>

---

# Appendix A: CLI usage

```bash
Scpt file.axc               # execute a file
Scpt -e '$print("hi");'      # execute inline code (statements need a semicolon)
Scpt -i                      # interactive REPL
Scpt -c file.axc            # compile to .axp
Scpt -o out.axp -c f.axc   # choose the compile output
Scpt -x file.axp            # execute the compiled product
Scpt -j file.axc            # print the compiled AST (extension functions show as EXCALL, the host registry is not checked)
Scpt -p /path -p /lib        # add a search path
Scpt --overflow-check        # enable integer overflow/shift checking
Scpt --max-stack N           # script frame depth limit (default 1024, 0=unlimited)
Scpt --max-vecfill N         # vec fill count limit (default 0 = unlimited)
Scpt -c --embed f.axc       # self-contained compile (§11.5): link/env are errors, imports must resolve
```

`--embed` takes effect only together with `-c` (any other mode is an error). An embed product is a single self-contained .axp: copy it away and it runs, with no dependence on the source tree.

**Suffix conventions**:

- `.axc` source, `.axp` compiled product. For a top-level file the engine decides the kind from the content and does not insist on the suffix; on import an explicit `.axc` forces the source path (a compiled payload there → `ImportError`), while `.axp` and no suffix fall back to content sniffing.
- **Suffix guessing**: when an import/link path does not state a suffix, the engine first looks it up without one, and only then guesses:
  - `import "foo"` → first `foo`, then `foo.axp`, finally `foo.axc`
  - `link "foo"` → first `foo`, then `foo.so` (Linux) / `foo.dll` (Windows) / `foo.dylib` (macOS)
- **Cross-platform advice**: do not write a platform-specific suffix (such as `.so`) in a link path; let the engine guess, which keeps deployment portable.

<div style="page-break-after: always;"></div>

---

# Appendix B: C++ Host API

## 14. Extension functions `$xxx`

### 14.1 Overview

The extension mechanism gives scripts superset capabilities of the engine platform. The base engine is **zero extensions** — any `$xxx` call is a compile error in the normal compile path (§2.1). The host registers extension functions and predefined constants as needed through `engine::set_extend()` and `engine::set_define()`.

Two motivations:
1. **System/IO interaction**: script functions cannot do file reads and writes, command execution and so on — in a base engine all of that depends on `link "base"`. Extension functions lift that class of capability to engine-level builtins, with no link needed.
2. **Compiler-specific extensions**: capabilities specific to the script language itself (metaprogramming, compile-time tools, debugging interfaces and so on) are not suited to being exposed under an ordinary function name, and the `$` prefix namespace gives them a clear semantic boundary.

### 14.2 Syntax

Extension functions are registered by the engine host and use the special `$`-prefixed naming:

    $foo(arg1, arg2)

- `$` is a syntax marker, not part of the name (the host registers the bare name `foo`)
- compile-time check: an unregistered extension function is a compile error in the normal compile path (inside `eval` / `@` the tables are unknown at parse time, so it is a run-time `NameError`)
- arguments and types are the function's own responsibility
- **Argument passing**: only a **bare variable** is passed by reference (it points at the variable's storage slot); an index, member, literal or expression is always **evaluated into a copy** and handed to the function. An in-place native function (such as `$vec_push`) that receives `m["a"]` is modifying a copy and **the change does not land back in the container** — to modify in place, use a path assignment: `m["a"][null] = 7`

### 14.3 Relation to the builtin functions

Extension functions are at the same level as the builtins `int()` `float()` `vec()` and the rest:
- not readable through `@` reflection (`@("$name")` without parentheses → TypeError; calling through `@("$name")(...)` does work)
- the call form is exactly the same

### 14.4 Naming restrictions

`$` is a reserved symbol and identifiers do not contain `$` — so the `$xxx` form naturally belongs to extension functions alone. The name after `$` must be identifier-shaped and must not be a reserved word; `set_extend` / `set_define` refuse anything else (a registered name that the source cannot spell would be unreachable).

### 14.5 How to register

```cpp
auto eng = engine::create(cfg);
// register extension functions
eng->set_extend("fread", ext_fread);
eng->set_extend("fwrite", ext_fwrite);
eng->set_extend("exec", ext_exec);
// register predefined constants
eng->set_define("PI", 3.14159);
eng->set_define("VERSION", "1.0.0");
```

### 14.6 Suggested extension functions

The host may register the following extension functions as needed; the base engine does not provide them:

| Function | Arguments | Return | Description |
|------|------|--------|------|
| `$print(...)` | any | null | formatted output to stdout |
| `$input()` | none | string | read a line from stdin |
| `$fread(path)` | path: string | string | read the file's contents |
| `$fwrite(path, content)` | path, content: string | bool | write the file |
| `$exec(command[, timeout])` | command: string, timeout?: int | map | run a command, returns {output, excode, success} |
| `$tojs(v[, compact])` | v: any, compact?: bool | string | to a JSON string |
| `$fmjs(s)` | s: string | any | a JSON string to a variant |
| `$datetime()` | none | map | a snapshot of the current local time |

## Engine

```cpp
#include "ascript.h"
using namespace alx;

// default configuration
script::engine* eng = script::engine::create();

// custom configuration (every field optional, persist across reset)
script::engine_config cfg;
cfg.max_stack = 2048;
cfg.overflow_check = true;
eng = script::engine::create(cfg);

// execute source
auto res = eng->exec(bytes_view(bytes("var x = 1;")), "");
// execute a file
res = eng->exec("/path/to/script.axc");

// res: { value, elapsed_us, error }
if (res.error == script::error_type::NoError) {
    std::cout << res.value.to<int_64>() << "\n";
}

// settable at run time as well
eng->set_max_stack(0);           // 0 = unlimited (mind the C++ stack overflow risk)
eng->set_overflow_check(true);   // overflow checking

// defaults: max_stack=1024, max_vecfill=0 (unlimited)
//           overflow_check=false, parse_depth=1024

delete eng;
```

## Execution hook (hook / trap)

The host attaches one callback through `set_hook`: resource control (interrupting exec on a checkpoint budget, gating import/link loads) + breakpoint debugging (`trap()`) + run-time data inspection (the `wkdt` read-only execution view). **Inside the callback no engine method may be touched** (exec/compile/reset/set_hook and so on) — once one is called, hkdt and every query result are no longer guaranteed; the queries are pure reads with no re-entry.

```cpp
enum class hook_event { exec, import, link, trap, debug, verify };
// exec:        instruction checkpoint (info = checkpoints so far)
// import/link: a load request (info = resolved absolute path, or `@<key>` for an embedded module)
// trap:        a script breakpoint (info = {here: position map, args?})
// debug:       a statement boundary (info empty; read wkdt_pos(); needs debug_enable)
// verify:      a compiled .axp is about to be decoded (info = {path, encrypted, desc}; write key to *key when encrypted)
// Any event returning false (or throwing) raises an uncatchable InterruptedError and aborts the run.

struct hook_info {
    hook_event type;
    variant info;           // event payload (see above)
    std::string* desc;      // reason for a refusal/interrupt: write *desc, the engine reads the last write
    bytes* key;             // verify key output slot (non-null only on verify when encrypted is true)
    void* hkdt;             // host data handed to set_hook, forwarded on every event; the engine never dereferences it — its lifetime is the host's (valid while installed)
    const void* wkdt;       // read-only execution view (valid during the callback only)
    uint_64 freq;           // checkpoint frequency: the engine fills in the current interval, the callback may change it (the only back channel)
};
using hook_fn = bool (*)(hook_info& _info);

eng->set_hook(fn, ud, interval);  // interval=0 → no exec events (other events still fire); fn=nullptr → off
```

**trap breakpoints**: a script's `trap()` / `trap(x)` fires `hook_event::trap` regardless of `interval`; `info = {here: posmap, args?}` (`args` present only when given). With no hook attached, it is a no-op and the argument is not evaluated. Returning `false` (or throwing a C++ exception, which sets `desc` to `"hook callback threw exception"`) raises an uncatchable `InterruptedError`.

**The freq back channel (single-stepping)**: writing `freq` inside the callback changes the checkpoint frequency (m_insn has been zeroed, counting restarts from zero after the return) — `freq = 1` is single-step (the next instruction fires an exec checkpoint), `freq = 0` turns exec events off (trap is unaffected). freq is a **persistent setting the engine does not restore** (it survives a script exception until the host writes it again). Step/step-out actions are implemented on the host side: step out = `freq = 1` plus observing `wkfm_size()` grow shallower at each checkpoint (deciding on function-frame boundaries with `wkfm_func() != "?"`). An `exec` checkpoint itself carries only a sequence number; for statement-level positions, enable `debug_enable` and query `wkdt_pos()` / `wkdt_fpos()` (or use `trap()` anchors).

**The wkdt execution view** (queried during the callback; semantically it trusts the host absolutely — arguments are never validated, and a wrong argument = UB; valid during the callback only):

```cpp
// ── config ──
const engine_config& wkconfig() const;                // configuration of the engine being observed
// ── frames (_i = 0 is the top level) ──
uint_64 wkfm_size() const;                            // stack depth, 0 = top level
std::string wkfm_func(uint_64 _i) const;              // reverse lookup by name for a named frame; eval frame → "eval"; block/loop frames and unknown lookups → "?" (=="?" means not a function frame)
const void* wkfm_eptr(uint_64 _i) const;              // the frame's entity handle
std::vector<std::string> wkfm_data_keys(uint_64 _i);  // frame locals (parameters+locals+named data), free slots excluded
const variant* wkfm_data_cptr(uint_64 _i, const char* _key) const;
// ── entity ──
const void* wken_of(const variant* _v) const;         // value → handle; null/non-ent → nullptr
const void* wken_root() const;                        // the root entity handle
std::vector<std::string> wken_data_keys(const void* _e);  // ent-level globals (frame data excluded; an ent with no frame = everything)
const variant* wken_data_cptr(const void* _e, const char* _key) const;
std::string wken_file(const void* _e) const;          // full path, empty → "::"
const std::string& wken_path(const void* _e) const;   // full resolved path by reference (no copy); root answers home directory (empty when none)
std::string wken_name(const void* _e) const;          // m_alias
const void* wken_pptr(const void* _e) const;          // parent entity, none → nullptr
// ── link ──
const void* wklk_of(const variant* _v) const;         // value → handle; null/non-link → nullptr
std::vector<std::string> wklk_data_keys(const void* _l);  // every named slot in the store (module-level functions and area objects included)
const variant* wklk_data_cptr(const void* _l, const char* _key) const;
std::vector<std::string> wklk_area_funs(const void* _l, const char* _area);  // the area's internal function names
const void* wklk_pptr(const void* _l) const;          // parent entity, none → nullptr
// ── type inspection (mirrors engine::type / desc / view) ──
std::string wktype(const variant& _v) const;          // the name type() gives _v, link names included
bool wkdesc(const anyptr& _h, std::string& _out) const;  // printable one-line summary of a handle; false = none
bool wkview(const anyptr& _h, variant& _out) const;   // view payload of a handle (opaque to the engine); false = none
// ── value kind tests (dispatch on anyptr values in a store; test wkis_* first to pick the query path) ──
bool wkis_ent(const variant* _v) const;   // an import binding
bool wkis_link(const variant* _v) const;  // a link binding
bool wkis_func(const variant* _v) const;  // a function object
bool wkis_area(const variant* _v) const;  // an area host
// ── statement position (per statement; needs debug_enable) ──
varmap wkdt_pos() const;                  // the statement being executed: {row, col, ofst, file}; row 0 = the position is unknown
uint_32 wkdt_row() const;                 // row of the statement being executed (0 = unknown)
uint_32 wkdt_col() const;                 // column of the statement being executed (0 = unknown)
std::list<varmap> wkdt_fpos() const;      // the statement chain, innermost first: {row, col, ofst, file, func}, the top level last
```

**Example** (a trap breakpoint printing the position + frame chain + locals):

```cpp
static std::string cli_val(const variant& v);  // host helper: variant → printable string (see example/Scpt)

static bool cli_hook(script::hook_info& info) {
    if (info.type != script::hook_event::trap) return true; // let the import/link gate through
    auto& m = info.info.to<varmap>();
    auto& here = m.value("here").to<varmap>();
    std::cout << "[trap] " << here.value("file").to<std::string>() << ":"
              << here.value("row").to<int_64>() << ":" << here.value("col").to<int_64>();
    if (m.contain("args")) std::cout << "  arg=" << cli_val(m.value("args"));
    std::cout << "\n";
    for (uint_64 i = info.wkfm_size(); i > 0; i--) {
        std::cout << "    at " << info.wkfm_func(i - 1) << "\n";
    }
    return true;
}
```

## Host function binding

Use a link module and register through `fwrap::bind` inside `alexis_script_load`:

```cpp
// link/myadd.cpp
#include "ascript.h"
using namespace alx;
using namespace alx::script;

static void my_add(fwrap& args) {
    int_64 a = args[0].to<int_64>();
    int_64 b = args[1].to<int_64>();
    args.freturn(variant(a + b));
}

extern "C" void alexis_script_load(fwrap& args) {
    args.bind("add", my_add);
}
```

```js
// script side
link "myadd" as m;
m.add(1, 2);  // 3
```

A link that hands out `anyptr` handles can name their types as well, so the script's `type()` answers the module's own name instead of `"unknown"` (the full contract is in `api.md` §11.5):

```cpp
extern "C" void alexis_script_load(fwrap& _fw) {
    _fw.bind(anyptr_ex<cv::Mat>::rid, "cv::Mat", fn_desc, fn_view);
}
```

## engine interface semantics

**The engine_config struct (the `create(cfg)` argument)**:

```cpp
struct engine_config {
    // the product gate — set at creation or with set_etype / set_vtype, read back with config()
    std::string etype;
    uint_64 vtype = 0;

    // runtime
    bool overflow_check = false;
    bool debug_enable = false;
    bool opt_enable = true;
    size_t max_stack = 1024;    // 0 = unlimited
    size_t max_vecfill = 0;     // 0 = unlimited
    size_t parse_depth = 1024;
    size_t yield_limit = 256;     // yield queue capacity, 0 = unlimited
    size_t yield_nest = 64;       // yield() nesting levels, outermost counted as one; 0 = unlimited
    uint_32 yield_rsvprio = max_uint_32; // priorities above this are host-reserved; a handle is clamped to it

    // import search paths
    std::list<std::string> search_paths;

    // hook — fn/ud/interval; fn=nullptr -> off; interval=0 -> no exec events
    hook_fn hook_fn_ptr = nullptr;
    void* hook_ud = nullptr;
    uint_64 hook_interval = 0;

    // pipe — null = host default (stdio); the engine never calls them, it only stores the handles
    pipe_in pipe_in_ptr = nullptr;
    void* pipe_in_ud = nullptr;
    pipe_out pipe_out_ptr = nullptr;
    void* pipe_out_ud = nullptr;

    // host type-naming callback — set with set_type_extend(), read back with config()
    type_ex type_ex_ptr = nullptr;
    void* type_ex_ud = nullptr;
};
```

Every field is optional and persists across `reset()`. fwrap reads the current configuration through `config()`.

**IO redirection**: `pipe_in`/`pipe_out` are function pointers the engine never calls; it only stores the handles for the user to keep and redirect with:

```cpp
using pipe_out = void (*)(const std::string* _out, void* _ud); // engine -> host output
using pipe_in = std::string (*)(void* _ud); // host -> engine input
```

The user can set the IO pipes through `set_pipe()`, to redirect the IO of extension functions such as `$print`/`$input`.

**exec / compile**: `exec(data, home_dir)` executes source or compiled bytes (recognised automatically); `compile(data, home_dir, opt)` compiles to .axp under `compile_options` (`opt.compress = true` compresses). The file-path overload extracts home_dir automatically. `exec` returns `result{value, elapsed_us, error}` (both overloads) — for the `error` classes see the exception type table (§8.8); `compile` returns the `.axp` bytes (empty on failure, details through `on_cmpl`).

**call — C++ calling a script function**: `call(name, args)` looks up a script-defined def function in the root scope and calls it. `args` is a `varvec` (`std::vector<variant>`), and the return is a `result` (the same as exec's). def functions only — a native function is C++ already, so C++ can call it directly without going through the engine.

```cpp
// definition stage: exec injects the functions
eng->exec(bytes_view(bytes(
    "def process(x) { return x * 2 + 1; }"
    "var counter = 0;"
    "def inc() { counter = counter + 1; return counter; }")),
    "");

// call stage: a single call from C++
auto r = eng->call("process", {variant(int_64(21))});
// r.value → 43, r.error → NoError

// repeated calls; the state survives across them
auto r1 = eng->call("inc", {});  // → 1
auto r2 = eng->call("inc", {});  // → 2

// with STL algorithms: a lambda bridges the sort predicate
eng->exec(bytes_view(bytes(
    "def sort_by_age(a, b) { return a[\"age\"] < b[\"age\"]; }")),
    "");
std::vector<variant> rows = /* the host's own rows */;
std::sort(rows.begin(), rows.end(), [&](const variant& a, const variant& b) {
    auto r = eng->call("sort_by_age", {a, b});
    return r.value.to<bool>();
});

// loops / batches: use exec and let the script drive the control flow
// (hand the data to the script first — e.g. bind it via load(), or pass it as an argument)
eng->exec(bytes_view(bytes(
    "for (var x : data) { process(x); }")),
    "");
```

Design points:
- **root scope only**: the root store is the only one consulted, the same path as `load(name)`
- **direct VM invocation**: every call resolves the compiled `call_able` and runs `vm_call_def` directly, without building a temporary AST
- **recursion safe**: a def may recursively call other defs (tail-recursion TCO included); verified
- **exception handling**: the shared ladder of exec (`walker::run_entry` — `script_exception` → `std::exception` → `...`), and the exception path only ends that run: nothing is reset
- **callable between two execs**: once an exec has finished, `state.current` points at the root and frames is empty

**Version gate**: before executing an .axp its compile-time version tag is checked (a default engine — no `set_etype`/`set_vtype` — leaves the gate off entirely; once either is set it cannot be turned off):

- `etype` — the engine's major version identifier. It must match what `set_etype()` set, otherwise the product is refused (VersionError)
- `vtype` — the extension support level. Host-registered `$xxx` extensions are conventionally **only added, never removed**: an old .axp always runs on a new engine; it is refused only when the .axp asks for a support level beyond the current engine's

The version convention: extensions only added, never changed → a minor version step; deleting/modifying an extension, or a syntax or semantic change → an engine major version (`etype`) change, and old .axp files are no longer compatible.

**Lifetime and thread safety**: an engine is single-threaded (several engines may run in parallel across threads); module execution state (template/instance) is isolated per engine, and the only things shared across engines are read-only resources (compiled AST / dlopen handles), so import/link are concurrency-safe. `get_csys()` returns the **resource layer's** event signal reference — its lifetime ≥ any engine (the resource layer is destroyed only after the last engine), so once connected there is nothing to clean up per engine; the callback signature is `(uint_64 tid, const string& msg)`, with tid the full-width thread id (`alx::this_tid()`), which distinguishes event sources in a multi-engine setting. Event kinds (the instance layer is silent): `ast load/unload` (parse / cache deletion), `link load/unload` (dlopen/dlclose, `LoadLibrary`/`FreeLibrary` on Windows), `link error` (the load did not succeed — `link error: <op> failed: <path>: <detail>`).

**reset()**: clears the engine state (module instances are released and the next import loads them again — the hot-reload path); the settings in config (max_stack and so on) persist.

**The execution interrupt hook (`set_hook`)**: see [Execution hook (hook / trap)](#execution-hook-hook--trap) above (and `api.md` §8) for the full `hook_event`, `hook_info`, and `wkdt` reference. In brief: `exec` checkpoints provide deterministic instruction-budget timeouts without wall-clock jitter; `import`/`link`/`verify` act as a hard load/decode firewall; returning `false` on any event raises an uncatchable `InterruptedError` (indistinguishable from `set_interrupt()`); no engine API may be called inside the callback; each engine's budget is independent and resets per `exec`.

## Signals

```cpp
eng->on_cerr.connect([](const std::string& s) { fprintf(stderr, "%s", s.c_str()); });
eng->on_cmpl.connect([](const script::compile_error& e) {
    printf("%u:%u: %s\n", (unsigned) e.loc.row, (unsigned) e.loc.col, e.msg.c_str());
});
// event signal: the resource layer (shared across engines), callbacks carry a thread id; the reference outlives the engine
eng->get_csys().connect([](uint_64 tid, const std::string& s) {
    printf("[%llu] %s\n", (unsigned long long) tid, s.c_str());
});
```

**Callback constraints (identical for all three signals)**: a callback may fire at any moment — including in the middle of an engine's **destruction/reset chain** (the unload event, for instance, is emitted on the destructor path of `delete eng`), and it runs on whichever thread emitted the entry (a `get_csys()` entry from the yield service's background pass arrives on that thread). A callback may only take the text: it must not block, **must not throw**, must not create or destroy engines, and must not call any engine API (exec/reset/compile and so on). The engine does not defend against a callback that breaks this. Keep it to environment-independent work: printing, logging, counting, notifying the outside world.

## The full engine interface table

> **Version differences**: the engine API may gain, lose or change methods as versions evolve; this document describes the current version. The actual header (`ascript.h`) is authoritative. The grouping below is by frequency of use.

### Core execution

| Method | Description |
|------|------|
| `exec(data, home_dir)` | execute source or compiled bytes (recognised automatically) → `result{value, elapsed_us, error}` |
| `exec(file_path)` | execute from a file path (home_dir extracted automatically) |
| `call(name, args)` | call a script-defined def function (looked up in the root scope); args is a `varvec` (the `varvec&&` overload moves only once the name resolves to a def), returns a `result`. def functions only (a native function is called from C++ directly, with no need to go through the engine). Exception handling is isomorphic to exec |
| `yield(name, args, pri, expiry, delay)` | queue a call to a root-scope def, serviced at the script's next `yield()` — `call()` serialized onto the running timeline (`api.md` §3.2b); returns `future<result>`, every outcome inside. `delay` holds the delivery ineligible until it elapses (granted by the yield service's background pass). Cross-thread; the `varvec&&` overload moves only on acceptance. `fwrap::currying` mints a caller-owned handle that carries the same delivery (§12.4) |
| `clr_yield(pri, maxcnt)` | settle queued deliveries without running them: oldest first, priority `<= pri`, at most `maxcnt` (0=unlimited), each as `YieldError("cleared")`; returns the count. Effective only while a run is in progress (otherwise 0). Cross-thread; the in-flight delivery is unaffected |
| `load(name, auto_create)` | read and write a root scope variable. Returns a `variant*` (nullptr when absent; created automatically when auto_create=true) |
| `compile(data, home_dir, opt)` | compile to `.axp` under `compile_options` (`compress`, `embed`, `target`: `bc`/`ast`/`both`, `hint`, `enc_key`, `enc_desc`); `embed=true` compiles self-contained (link/env are errors, imports must resolve; encrypted imported `.axp` embeds opaquely for runtime `verify`) |
| `compile(path, opt)` | compile from a file path under the same `compile_options` |

### Type inspection

| Method | Description |
|------|------|
| `type(v)` | the name script `type()` gives `v` (built-in names → owning link's registered name → host `set_type_extend` callback → `"unknown"`) |
| `desc(h, out)` | printable one-line summary of a link-registered `anyptr` handle; `false` when none is registered or empty |
| `view(h, out)` | opaque payload of a link-registered `anyptr` handle; `false` when none is registered or null |

### Configuration

| Method | Description |
|------|------|
| `config()` | the current `engine_config` reference (read-only) |
| `set_max_stack(n)` | frame depth cap (default 1024, 0=unlimited) |
| `set_parse_depth(n)` | parser nesting depth (default 1024) |
| `set_overflow_check(on)` | integer overflow / shift checking (default false) |
| `set_max_vecfill(n)` | vec fill count cap (default 0=unlimited) |
| `set_yield_limit(n)` | yield queue capacity (default 256, 0=unlimited) |
| `set_yield_nest(n)` | yield() nesting levels allowed, outermost counted as one (default 64, 0=unlimited) |
| `set_yield_rsvprio(n)` | priorities above n are reserved for the host; a currying handle's deliveries and clears are clamped to n (default max_uint_32 = nothing reserved) |
| `set_search_paths(paths)` | global search paths (`std::list<string>`, persist across reset) |
| `set_type_extend(fn, ud)` | host type-naming callback (`type_ex`): `type()` asks it for a value the script layer cannot name and uses the returned name as-is; null removes it |
| `set_debug_enable(on)` | statement-by-statement position tracking: the parser inserts a marker per statement and the VM records positions and fires `hook_event::debug`; off by default (an already compiled product stays without positions and reports row 0) |
| `set_opt_enable(on)` | enable or disable bytecode optimisation passes (`ascript_opt`) for subsequent compiles; on by default |

### Lifetime

| Method | Description |
|------|------|
| `create(cfg)` | create an engine instance, `cfg` optional (see `engine_config`) |
| `reset()` | reset the engine state (module instances are released, config settings persist, the next import loads again — the hot-reload path) |

### Extension functions ($xxx)

| Method | Description |
|------|------|
| `set_extend(name, fn)` | register an extension function. Returns bool — false when the name is not an identifier, collides with a script keyword/reserved word, or an existing static definition holds it |
| `del_extend(name)` | delete an extension function |
| `get_extend(name)` | get the handler (`native_func`) |
| `fid_extend(name)` | query whether an extension function exists (bool) |
| `set_define(name, value)` | register a static definition (read as `$name` with no parentheses). Returns bool — the name must be an identifier and not a reserved word; it shares the `$` namespace with the extension functions, so one name excludes the other |
| `del_define(name)` | delete a static definition |
| `get_define(name)` | get the definition's value (`variant`) |
| `fid_define(name)` | query whether a definition exists (bool) |

### Engine identity

| Method | Description |
|------|------|
| `set_etype(s)` | engine type (string), stamped in when an .axp is compiled and checked before execution once set (a default engine leaves the gate off); read back as `config().etype` |
| `set_vtype(n)` | engine version (uint_64), the extension support level, stamped in when an .axp is compiled; read back as `config().vtype` |

### Control and hooks

| Method | Description |
|------|------|
| `set_hook(fn, ud, interval)` | unified control hook: `exec` every `interval` checkpoints, plus `import`/`link`/`verify`/`trap`/`debug`. **Any event returning `false` raises an uncatchable `InterruptedError`**. `fn=null` → off; no engine API may be called inside the hook |
| `set_pipe(in, out, in_ud, out_ud)` | set the IO pipes (the engine never calls them, it only stores the handles for the user to keep and redirect with); null = host default (stdio) |
| `is_running()` | cross-thread query: true while an entry is running — `exec()` or `call()` (an atomic load) |
| `set_interrupt()` | cross-thread interrupt: sets the interrupt flag, honoured at the next checkpoint (an atomic store) |

### Signals

| Signal | Callback signature | Description |
|------|----------|------|
| `on_cerr` | `void(const string& msg)` | run-time error messages (Uncaught / NativeError and so on) |
| `on_cmpl` | `void(const compile_error& e)` | compile errors (`msg`, `loc.{path,row,col,index}`) |
| `get_csys()` | `signal<uint_64, const string&>&` | the event signal reference (shared by the resource layer, callbacks carry the thread id tid): `ast load/unload`, `link load/unload`, `link error`, and from the yield service's background pass `heartbeat overrun: …` / `heartbeat error: …` (the only entries emitted from the pool's own thread). Its lifetime ≥ any engine |

### Static utilities

| Method | Description |
|------|------|
| `unpack(data, out, key)` | unpack an .axp into a readable form (varmap): `bc` / `ast` (text dump) / `modules` (embedded module key→dump) / `info` (metadata, incl. `encrypted`/`enc_desc`) / `hint` (in clear); pass `key` for encrypted .axp |
| `prtast(data, key)` | print the AST (source, or an .axp built with `compile_target::ast`/`both`; refuses bytecode-only .axp; `$xxx` shows as an EXCALL node) |
| `prtbc(data, opt, key)` | disassemble bytecode from an .axp, or compile and disassemble source (`opt = true` enables optimisation passes) |
| `prtfmt(data)` | lexical-level formatting (no parse needed, so syntactically incomplete input works; 4-space indent, K&R braces, spaces around operators) |
| `prtinf(data)` | dump .axp metadata (etype/vtype/file/name/imports/links/time/encrypted/enc_desc/info, without the bytecode/AST) |
