# alxbase — API Manual

`alxbase` is the **zero-dependency base layer** of AlxLib: byte buffers, type-erased values, JSON/XML, string utilities, binary serialization, crypto/digest, date/time, the factory and a few general facilities. The layers above -- `alxcore` / `alxcomm` / `alxscpt` -- all depend on it.

- Header directory: `include/alxbase/`
- Library: `libalxbase.so` (or the merged static library `alxlib.a`)
- Namespace: `alx` (string utilities under `alx::strutil`, CSV under `alx::csv`, binary serialization under `alx::varsolid` and `alx::ser`, hashing under `alx::hash`, type lists under `alx::typelist`)

```bash
g++ -std=c++17 -I include -I include/alxbase main.cpp \
    -L bin -lalxbase -Wl,-rpath,$PWD/bin
```

This manual is about **how to use** the library; the relevant edge cases are stated where they come up.

---

## 1. Basic types and utilities (`abase.h` / `autility.h` / `aalgo.h` / `arefcount.h` / `aobject.h`)

### 1.1 Fixed-width aliases and constants

| Alias | Meaning | Alias | Meaning |
|---|---|---|---|
| `int_8` / `int_16` / `int_32` / `int_64` | `char` / `short` / `int` / `long long` | `uint_8` … `uint_64` | the matching unsigned types |
| `real_32` / `real_64` | `float` / `double` | `uint_XX_npos` | the not-found sentinel of that width (its own maximum) |

Constants: `max_int_32` / `max_uint_64` / `max_real_64`, `min_int_32` … and `uint_64_npos` (= `max_uint_64`, what a failed search returns).

### 1.2 Compile-time classification traits

```cpp
alx::is_integer<T>    // int_8/16/32/64
alx::is_uinteger<T>   // uint_8/16/32/64
alx::is_realnum<T>    // real_32/64
alx::is_number<T>     // one of the three above
alx::is_lossless<From, To>   // whether From → To loses nothing (no narrowing, no lost sign, no float truncation)
```

`is_lossless` is the check behind the cross-type numeric conversion of `variant::to<T>()`: the conversion happens only when nothing is lost, and the default comes back otherwise.

### 1.3 Bit and byte operations

```cpp
alx::byte_reverse(v);        // reverse the byte order (16/32/64)
alx::bit_reverse(v);         // reverse the bit order (8/16/32/64)
alx::bit_align(v, n);        // round up to a 2^n boundary; the compile-time form is bit_align_v<v, n>
alx::bit_get(obj, offset);   // read bit offset
alx::bit_set(obj, offset, state);
```

### 1.4 General helpers

```cpp
alx::safe_delete(ptr);            // delete then null; pass true as the second argument for an array
alx::safe_set(ptr, value);        // assign through ptr; a null pointer is a no-op
alx::r_interpret<T>(ptr);         // view the memory at ptr as a T&; ptr has to be aligned for T
alx::m_interpret<T>(ptr);         // the same read, answered by value through memcpy, any alignment
alx::m_interpret(ptr, v);         // the writing side: memcpy v into ptr
alx::max_value(a, b); alx::min_value(a, b); alx::border(v, lo, hi);
alx::cond_value(cond, t, f);      // the ternary operator as a function
alx::map_value(map, key, def);    // map lookup, def on a miss (std::map / unordered_map alike)
alx::this_tid();                  // the calling thread's id as an integer
```

Which of the two to pick: the whole buffer of a `bytes` is aligned from offset 0 on and can be read directly, while **`bytes_view` gives no alignment guarantee** (it is a sub-view at an arbitrary offset), and neither does a cursor walking a serialized buffer or a message, nor a `void*` handed in by the caller -- those three always use `m_interpret`. An internal buffer that is aligned for what goes in it (a member `uint_8[64]`, say) keeps being read directly, leaving the alignment duty to one `memcpy` at the boundary.

### 1.5 General facilities

**`noncopyable`** -- the base class that deletes copying and keeps moving; `alx::is_noncopyable<T>` tests for it.

**`signal<Args...>`** -- a thread-safe signal/slot, where `connect` takes the write lock and `exec` / `operator()` take the read lock to emit:

```cpp
alx::signal<const std::string&> on_msg;
on_msg.connect([](const std::string& _s) { printf("%s\n", _s.c_str()); });
on_msg.exec("hello");
```

Forwarding to another signal goes through `connect(const signal&)`; `clear()` drops them all. `exec()` holds the read lock (an exclusive `std::mutex` below C++17) for the duration of the emission, so a slot must **not** `connect`, `clear`, or re-enter `exec` on the same signal.

**`single<T>`** -- a thread-safe lazy singleton (a C++11 function-local static) that is **not destroyed** at process exit:

```cpp
struct config { int port = 8080; };
config& cfg = *alx::single<config>::instance();
```

**`auto_delete<T>`** -- an RAII guard for a raw pointer, where `take()` hands the ownership on (the destructor deletes nothing then) and `drop()` only abandons the management.

### 1.6 Reference count (`arefcount.h`)

`ref_count` is the atomic reference counter a hand-written handle is built on, with three states: `unsharable` (no sharing), `static_ref` (a static object, never destroyed) and an ordinary count.

```cpp
ref.init_owned();          // count = 1
if (ref.ref()) { ... }     // raise the count; false when the object may not be shared
if (ref.deref()) { ... }   // lower the count; true means "still alive", false that the caller has to destroy it
ref.set_sharable(false);   // refuse sharing from now on (a later ref() returns false)
ref.is_shared();           // count > 1
```

### 1.7 Parent/child objects (`aobject.h`)

`object` provides a parent pointer and automatic unlinking (the constructor takes `_parent` and the node is detached from its parent at destruction). It is meant as the base of objects that hang in a tree.

> **Not implemented yet**: `aobject.h` ships declarations only, there is no implementation file for it in the repository (the `.cmake` list does not carry one), and instantiating it fails to link. For now it is only reserved in the design.

### 1.8 PBKDF2 (`aalgo.h`)

PBKDF2-HMAC-SHA256 (RFC 8018) derives a key from a password into a caller-owned buffer:

```cpp
alx::bytes pswd_buf(pswd), salt_buf(salt);
alx::uint_8 key[32];
alx::pbkdf2_hmac_sha256(pswd_buf.data(), pswd_buf.size(), salt_buf.data(), salt_buf.size(),
                        4194304, key, sizeof(key));
```

`_iterations` counts the rounds per block; the key lands in `_out`, `_dklen` bytes of it. Nothing is written when either count is 0 or `_out` is null. The offline cost of a guess is iterations × the password's entropy -- the function adds none of its own, so a weak password stays weak. The published password/salt rows are pinned in `gtest/alxbase/src/gt_aalgo.cpp`.

---

## 2. `bytes` / `bytes_view` -- byte buffers (`abytes.h`)

`bytes` is a **copy-on-write (COW)** byte buffer: copy construction and copy assignment only raise a reference count, and the deep copy (detach) happens when something really writes. `bytes_view` is a zero-copy read-only window.

### 2.1 Construction

```cpp
alx::bytes a;                                  // empty (null)
alx::bytes b(1024);                            // 1024 bytes, uninitialized
alx::bytes c(16, 0xFF);                        // 16 bytes, every one 0xFF
alx::bytes d("hello");                         // from a C string (the terminating '\0' is not part of it)
alx::bytes e(std::string("hello"));            // from a std::string
alx::bytes f(ptr, len);                        // copy len bytes from raw memory
alx::bytes g = alx::bytes::from_hex("48656c6c6f");   // "Hello" (either case is accepted)
alx::bytes h = alx::bytes::from_base64("SGVsbG8=");  // "Hello"
alx::bytes i = alx::bytes::from_ordinary(some_struct); // copy the bytes of a POD
```

### 2.2 Capacity and state

```cpp
b.null();      // no block at all (true after default construction)
b.empty();     // null, or size()==0
b.size(); b.capacity();
b.resize(n);   // the added tail is uninitialized; shrinking keeps the allocation
b.reserve(n);  // guarantee a capacity, only ever growing
b.fitsize();   // shrink the allocation to fit size (capacity aligned to 16 bytes)
b.clear();     // release the block (size/capacity read 0) -- an already empty object keeps its block and changes nothing
b.detach();    // deep-copy while shared, after which writing in place is safe
```

> A failed allocation **throws**: a size that cannot be represented (wrap-around) throws `std::length_error` and a malloc that fails throws `std::bad_alloc` -- the same line STL containers take, so a failure never turns into a silently empty object. `null()` still exists, but it means "empty" (default construction / `clear()`) and not "failed".

### 2.3 Data access

```cpp
uint_8* p = b.data();          // the non-const version triggers a detach
const uint_8* cp = b.cdata();  // read-only, no detach
b[0];                          // no bounds check
T& v = b.to<T>(offset);        // interpret the bytes at offset as a T (size and alignment are the caller's)
```

### 2.4 Slicing and searching

The copying and the zero-copy form come in pairs:

| Operation | Copying (returns `bytes`) | Zero-copy (returns `bytes_view`) |
|---|---|---|
| `_len` bytes from `_pos` | `mid(pos, len)` | `mid_view(pos, len)` |
| the left `_len` bytes | `left(len)` | `left_view(len)` |
| the right `_len` bytes | `right(len)` | `right_view(len)` |

`_len` is always **clamped** to the length available (never past the end, never an error).

```cpp
uint_64 i = b.find("HTTP", 4);          // search forwards; uint_64_npos when it is not there
uint_64 j = b.find("HTTP", 4, 10, 100); // limited to [10, 100)
uint_64 k = b.rfind(tag, tag_len);      // search backwards
b.find_ordinary(some_struct);           // find the bytes of a POD
bool  eq = b.equa("GET", 3, 0);         // compare 3 bytes from offset 0
b.equa_ordinary(some_struct, 8);
```

`find`'s `_from` / `_to` are a **half-open range**; `rfind`'s are **both inclusive** (`_rfrom` is the highest offset the pattern's *last* byte may occupy, `_rto` the lowest its *first* byte may occupy). `_to` passed `max_uint_64` (the default) means the end of the buffer.

### 2.5 Appending and writing out

```cpp
b.append("abc", 3);      b.append(std::string("x"));   b.append(other_bytes);
b.append_ordinary(pod);  // append the bytes of a POD
b << "abc" << other_bytes << std::string("y");         // operator<<
```

### 2.6 Conversion

```cpp
std::string s = b.to_string();       // the raw bytes (may hold '\0')
std::string hx = b.to_hex();         // a hex string, lowercase
std::string b64 = b.to_base64();
std::vector<uint_8> v = b.to_vector();
b.revers();                          // reverse the byte order in place
```

### 2.7 `bytes_view` -- the zero-copy window

`bytes_view` **holds the underlying `bytes` by value** (which keeps it alive) along with an offset and a length, and every position parameter is **relative to the window's first byte**:

```cpp
alx::bytes buf = read_something();
alx::bytes_view head = buf.left_view(16);        // the first 16 bytes, no copy
alx::bytes_view body = buf.mid_view(16);         // drop the head
uint_64 i = body.find("\r\n\r\n", 4);            // the position is relative to body's first byte
alx::bytes owned = body.to_bytes();              // materialize only when ownership is needed
```

The read-only interface is complete (`find` / `rfind` / `mid` / `left` / `right` / `equa` / `to<T>`) and there is no writing one to go with it. The `data()` of an empty view is `nullptr` only while the underlying `bytes` is `null()` -- `empty()` looks at the length and `data()` at the block, so test emptiness with `empty()` / `null()`.

---

## 3. `variant` and the containers (`avariant.h`)

### 3.1 Supported types

`variant` is a type-erased value container supporting `char` / `short` / `int` / `long long`, the four unsigned twins, `float` / `double`, `bool`, `bytes`, `std::string`, `varmap`, `varvec`, `varlst` and `anyptr`, plus `std::vector<T>` and `std::list<T>` for each of them.

```cpp
alx::variant v1 = 42;
alx::variant v2 = std::string("hello");
alx::variant v3 = std::vector<int>{1, 2, 3};   // this concrete type is stored, not a varvec
alx::variant v4;                                // empty (null)
```

The type is sorted out at construction: an `int` is stored as an `int`, `1.0f` as a `float`, and a `char*` as a `std::string`.

### 3.2 Reading a value

```cpp
int n = v1.to<int>();                 // on a type mismatch the default comes back (0 here); nothing is thrown
int m = v1.to<int>(7);                // with a default of your own
double d = v1.to<double>();           // across numeric types: converted only when nothing is lost (int → double is lossless)
v1.is<int>();  v1.is_string();  v1.is_map();  v1.is_vec();  v1.is_lst();
v1.is_integer(); v1.is_uinteger(); v1.is_number();
v1.to_integer();  // any signed integer → long long
v1.to_number();   // any numeric type → double
v1.type();        // the current type index; -1 means null
v1.type_name();   // the RTTI name (compiler-dependent)
```

**Note**: a cross-type numeric conversion goes through `is_lossless`, so a lossy direction such as `int → unsigned int` or `long long → int` answers the default rather than a truncated value.

### 3.3 Changing a value and overwriting

```cpp
v1 = 3.14;                 // straight assignment, and the type changes with it
int& r = v1.as<int>();     // on a type mismatch: `int{}` is stored in place and its reference comes back
int& r2 = v1.as<int>(7);   // on a type mismatch: 7 is stored
v1.destroy();              // empty it (back to null)
v1.null();
```

The difference between `as<T>()` and `to<T>()`: `to` only reads and hands back a default on a mismatch, while `as` **changes** the current value.

### 3.4 Container types

```cpp
alx::varmap m;                       // ordered string -> variant map, in key order
m.insert("port", 8080);              // a key already there is replaced; the entry comes back
m.try_emplace("port", 9090);         // a key already there keeps its value; {it, false} comes back
m["name"] = "alx";                   // a key that is absent is created with a default, then assigned
m.contain("port");  m.value("port", 0);  m.peek("port");  m.erase("port");  m.clear();
alx::variant removed = m.take("port"); // removed and handed over by move; a null variant when absent
for (auto it = m.begin(); it != m.end(); ++it) it.key(), it.value();

alx::varvec vec;   vec.push_back(1);  vec.push_back("x");   // std::vector<variant>
alx::varlst lst;   lst.push_back(1);                        // std::list<variant>
```

`varmap` / `varvec` / `varlst` are all **deep-copy value types** and can be built straight from a standard container: `varmap(std::map<std::string,int>)`, `varvec(std::vector<T>)`, `varlst(std::list<T>)`.

**`peek(key)`** is the pointer read: the stored value or `nullptr` when the key is absent — `const variant*` on a const map, `variant*` otherwise. It is one lookup with no iterator, and the pointer carries the same lifetime as `value()`'s reference (`json_object` inherits the same form).

### 3.5 Path navigation `select`

```cpp
alx::variant root = /* nested map/vec */;
const alx::variant& leaf = root.select({"server", "0", "port"}, alx::variant::def_val());
```

`select` descends segment by segment: a segment hits a key of a `varmap`, or is used as a decimal index into a `varvec` / `varlst`; any segment that misses answers `_def`.

An index segment goes through a **bounded decimal parse**: an empty segment, one holding a non-decimal character, and one beyond `uint_64` are all taken as "no match" and answer `_def`.

### 3.6 Comparison

`variant` supports `==` / `!=` (a comparison with a value of the same type; a different type is false), and a container type compares element by element.

---

## 4. JSON (`ajson.h`)

### 4.1 Value types

`json_value` supports 6: `json_object`, `json_array`, `long long`, `double`, `bool`, `std::string`.

```cpp
alx::json_value v1 = 42;              // every integer type is widened to long long
alx::json_value v2 = 3.14;            // double (float widens to double only in from_variant)
alx::json_value v3 = "text";          // char* → std::string
alx::json_value v4 = alx::bytes(...); // bytes is Base64-encoded into a string automatically
alx::json_value v5 = true;
```

### 4.2 Reading a value

```cpp
bool ok = false;
long long n = v1.to_intg(0, &ok);     // on a type mismatch _ok = false and the default comes back
const std::string& s = v3.to_string({}, &ok);
v1.is_null(); v1.is_intg(); v1.is_bool(); v1.is_double();
v1.is_string(); v1.is_array(); v1.is_object();
```

Every `to_*` has a const and a non-const version; the non-const one returns a writable reference.

### 4.3 Objects and arrays

```cpp
alx::json_object obj;
obj.insert("name", alx::json_value("alx"));   // a key already there is replaced (a duplicate key in the text keeps the last)
obj["port"] = 8080;                           // created when it is absent
obj.contain("name");  obj.erase("name");  obj.clear();

alx::json_array arr;
arr.append(alx::json_value(1));               // append makes a copy of its own, and the array owns it
arr.append(2);                                // json_value built implicitly
arr.size();  arr[0];  arr.at(0);
arr.clear();                                  // delete every element (so does the destructor)
arr == other;                                 // element-by-element comparison (not a comparison of pointers)
```

Inside, `json_array` is a `std::vector<json_value*>`: a copy is **deep**, a move takes the elements over, and destruction deletes them. The `erase` / `pop_back` / `resize` inherited from vector **know nothing of ownership** (they leak or double-free), so pair them with hand-kept bookkeeping if you use them.

### 4.4 Parsing and generating

```cpp
// parse
bool ok = false;
alx::json_object obj = alx::json_doc::from_json(std::string(R"({"a":1})"), &ok);
alx::json_value  val = alx::json_doc::from_value("[1,2,3]", &ok);
if (!ok) { /* the parse failed, an empty object came back */ }

// generate
std::string compact   = alx::json_doc::to_json(obj, true);
std::string indented  = alx::json_doc::to_json(obj, false);
std::string one_value = alx::json_doc::to_string(val, true);

// moving form: the tree is eaten as it is serialized (each entry handed back the moment it is written,
// so the peak is on the order of max(tree, text))
std::string compact2  = alx::json_doc::to_json(std::move(obj), true);   // obj is an empty shell afterwards
std::string one_value2 = alx::json_doc::to_string(std::move(val), true); // the payload is taken; the container stays

// string escaping: the first _ofst bytes of _dst are left alone, the escaped text is written from _ofst on,
// and _dst is resized to _ofst + the result length
std::string s = "\"a\"\n";
alx::json_doc::escape(s);                    // the whole string in place = escape(s, s, 0)
std::string out = "prefix";
alx::json_doc::escape(s, out, out.size());   // appending: one pass, flat runs copied in bulk
alx::json_doc::descape(s);                   // unescape in place; the three-argument form follows escape's contract
```

The escape set follows RFC 8259: `"`, `\` and every control character in U+0000-001F (the short forms `\b \f \n \r \t`, the rest `\u00xx`); keys and values follow the same set.

The test for a failed parse always goes through `_ok`: without it, a failure cannot be told from "the content was empty".

### 4.5 Interconversion with `variant`

```cpp
alx::variant var = val.to_variant();                 // json → variant
alx::json_value back = alx::json_value::from_variant(var);   // variant → json

alx::varmap vmap = obj.to_varmap();
alx::json_object obj2 = alx::json_object::from_varmap(vmap);
alx::varvec vvec = arr.to_varvec();
alx::varlst vlst = arr.to_varlst();
alx::json_array arr2 = alx::json_array::from_varvec(vvec);
alx::json_array arr3 = alx::json_array::from_varlst(vlst);
```

The mapping `from_variant` applies: an integer → `long long`, a float → `double`, `bytes` → a Base64 string, `varvec` → `json_array`, `varmap` → `json_object`; an unsupported type gives a null `json_value`.

**Moving conversion** (the payloads change hands one by one and the source is left an empty shell that **may only be destroyed afterwards**):

```cpp
// forward: a static overload, so only std::move (or a temporary) selects the moving version, and an lvalue falls back to the copying one
alx::json_value jv = alx::json_value::from_variant(std::move(var));
alx::json_object o2 = alx::json_object::from_varmap(std::move(vmap2));
alx::json_array a2 = alx::json_array::from_varvec(std::move(vvec2));
alx::json_array a3 = alx::json_array::from_varlst(std::move(vlst2));

// reverse: the take_ name itself says "take it away and leave it empty" (as mmap::take_all does); an lvalue or an rvalue both work
alx::variant back2 = jv.take_variant();
alx::varmap vm = obj.take_varmap();
alx::varvec vv = arr.take_varvec();
alx::varlst vl = arr.take_varlst();
```

- The semantics: the heap buffers of `std::string` / `bytes` / containers **change hands one by one** (no copy), so the peak is one copy and not two, and the source is an empty shell (same type, no content).
- Why the reverse is another name rather than `to_variant() &&`: giving a parameterless const member a `&&` qualifier first forces `const &` onto the existing one, which changes the symbol and breaks the ABI (`_ZNK…` → `_ZNKR…`); `take_*` costs nothing.
- The two that cannot be spared: `bytes` needs Base64 encoding (which necessarily allocates a copy), and a stack-inlined scalar has no heap block to begin with.

---

## 5. XML (`axml.h`)

`xml_value` is one element: a name plus an attribute table plus a content list. `xml_object` is the document root, with the "global content" (comments, PIs, DTD) around it.

### 5.1 Structure

```cpp
alx::xml_object doc("root");
alx::xml_value& child = *doc.cont().add_elem("item", {{"id", "1"}}, {"text"});
child.attr().insert("class", "a");     // the attribute table (unordered_map)
child.cont().add_text("hello");        // append text
child.cont().add_note("a comment");    // a comment
child.cont().add_cdat("<raw>");        // CDATA
child.cont().add_enty("nbsp");         // an entity (serialized as &nbsp;)
```

Content kinds (`xml_value::content_type`): `ELEM`, `TEXT`, `NOTE`, `PI__`, `DTD_`, `CDAT`, `ENTY`.

### 5.2 Walking it

```cpp
const std::list<alx::xml_value::content_meta>& items = elem.cont().container();
for (const auto& meta : items) {
    if (meta.is_type(alx::xml_value::TEXT)) { const std::string& t = *meta.stri_; }
    if (meta.is_type(alx::xml_value::ELEM)) { const alx::xml_value& e = *meta.elem_; }
}
std::list<alx::xml_value*> hits = elem.cont().get_elem("item");   // child elements by name
elem.attr().value("id");     elem.attr().contain("id");
```

### 5.3 Parsing and generating

```cpp
bool ok = false;
alx::xml_object doc = alx::xml_object::from_bytes(xml_bytes, /*skip_blanks=*/true, &ok);

alx::bytes out = doc.to_bytes(false);        // the compact and the indented form
std::string esc = alx::xml_value::escape("<a&b>");
alx::json_value j = elem.to_json();          // element → JSON view
```

---

## 6. CSV (`acsv.h`)

Namespace `alx::csv`. A **plain text matrix**: the outer `varvec` is rows and the inner one cells, with `row 0` the header row and every cell a `std::string`. The core takes "raw pointer + length" (a `bytes` / `mmap` / socket buffer can be fed straight in), and the `std::string` version is a thin wrapper in the header.

### 6.1 Reading

```cpp
bool ok = false;
alx::varvec rows = alx::csv::from_bytes(text.data(), (alx::uint_64) text.size(),
                                        /*delim=*/',', /*strict=*/true, &ok);
// or feed a std::string directly
alx::varvec same = alx::csv::from_bytes(text, ',', true, &ok);

// reading a value takes two hops: table → row → cell (variant does not index)
std::string head = rows[0].to<alx::varvec>()[0].to<std::string>();  // cell 0 of the header row
std::string cell = rows[2].to<alx::varvec>()[1].to<std::string>();  // cell 1 of row 2

// loose mode: no field count is checked, so each row keeps its own (the matrix may be ragged)
alx::varvec loose = alx::csv::from_bytes(text, ',', /*strict=*/false, &ok);
```

The encoding is detected automatically (UTF-8 read as is, a UTF-8 BOM stripped, UTF-16 converted as a whole / GBK cell by cell) and the output is always UTF-8. A failure is always "an empty `varvec` and `*_ok == false`": an unclosed quote, junk behind a closing quote, a quote inside a field that was not opened with one, a delimiter outside the allowed range, a cell the cell-by-cell conversion cannot decode (a mangled sequence cut by the delimiter), and a field count that disagrees in strict mode.

### 6.2 Writing

```cpp
alx::bytes out   = alx::csv::to_bytes(rows);                 // returning form
alx::bytes moved = alx::csv::to_bytes(std::move(rows));      // consuming form: a row handed back per row written, peak max(table, output)

alx::bytes buff;                     // streaming: an append returning false means "does not fit" and stops the walk there
alx::ostream_buff sink(buff);
bool all = alx::csv::to_bytes(rows, sink, ',');
```

A cell must hold a `std::string`, else the whole call fails -- this module does not pick the text form of a number or float for the caller (the library's own float display rule is there for the script to display with, and writing data with it would lose precision silently). **An empty table is written out as a non-null empty `bytes`**; only a failure gives a null `bytes` (`null() == true`; the streaming form reports it as a bool). The delimiter has to be ASCII (`< 0x80`, and not `"` / CR / LF / NUL). The output ends rows with `\n`, is UTF-8, carries no BOM, and quotes only where it must; the only cell of a row, when empty, is written `""`, and it still reads back as that one empty cell.

---

## 7. String utilities (`astring.h`)

Namespace `alx::strutil`. The core functions each have a "raw pointer + length" version (for zero-copy use) and a `std::string` convenience one.

### 7.1 Formatting and slicing

```cpp
std::string s = alx::strutil::format("port=%1 host=%2", std::to_string(8080), "localhost");  // %1 %2 ... (args convert to std::string)
alx::strutil::left(ptr, len, index, count);   // count bytes taken leftwards from index
alx::strutil::right(ptr, len, index, count);  // count bytes taken rightwards from index
```

### 7.2 Searching and splitting

```cpp
alx::strutil::check(str, tag, start);                 // prefix comparison
alx::strutil::find(str, tag, from, to);               // forwards
alx::strutil::rfind(str, tag, rfrom, rto);            // backwards
alx::strutil::split("a,b,c", ",");                    // → {"a","b","c"}
alx::strutil::join({"a","b"}, ",");                   // → "a,b"
alx::strutil::compute_lps(pattern);                   // the KMP LPS table
alx::strutil::stringfy("hello");                      // → "\"hello\"" (wrapped in double quotes)
alx::strutil::remove_all(str, ' ');                   // delete every occurrence in place
```

`split` with an **empty delimiter** cuts into single bytes: it returns `len + 2` elements (one empty element at each end plus one per byte).

### 7.3 UTF-8 encoding and decoding

```cpp
std::string u = alx::strutil::to_utf8(0x4E2D);        // code point → UTF-8 bytes
size_t next = 0;
uint_32 cp = alx::strutil::from_utf8(s, 0, next);     // decode one code point and take the next offset
```

### 7.4 Code conversion

```cpp
alx::strutil::CODE_FORMAT f = alx::strutil::detect_format(ptr, len);   // probe the encoding (a BOM-only read is possible)
std::string utf8 = alx::strutil::code_conver(gbk_str, alx::strutil::UTF8, alx::strutil::GBK);
std::wstring w = alx::strutil::to_wstring(utf8);
std::string back = alx::strutil::from_wstring(w);
```

The format constants: `GBK` / `UTF8` / `UTF8_BOM` / `UTF16_LE` / `UTF16_BE` (with `_BOM` variants), and `AUTO` may be passed as the source format to detect it.

---

## 8. Binary serialization (`avarsolid.h` / `aserial.h`)

### 8.1 `varsolid` -- `varmap` to and from binary

```cpp
alx::varmap m;
m["port"] = 8080;
m["name"] = "alx";

alx::bytes blob = alx::varsolid::to_bytes(m);          // serialize (an empty bytes when it fails)
alx::varmap back = alx::varsolid::to_varmap(blob);     // decode (an empty varmap when it fails)
alx::varsolid::is_valid(blob);                         // check the header and tail only, decoding nothing

// reach a value by path without decoding the whole blob
alx::variant port = alx::varsolid::get_value(blob, {"port"}, 0);
```

A path segment of `get_value`: a key at a `varmap`, a decimal index at a `varvec` / `varlst`; any segment that is not valid or is not there answers `_def` as the contract says.

### 8.2 `aserial` -- the generic serialization framework

`alx::ser` provides the three layers `serable` / `serer` / `deserer`: `serable` defines the element types and the data types, `serer` encodes and `deserer` decodes. Before use, the type handlers that will be needed have to be registered in `deserer::CORE_BASE` / `CORE__VEC` / `CORE_LIST` -- `map_read<BIT16, COREFUNC>` tables, one handler per type id (inside the library an initialization entry fills them once, through `conver`; an outside registrant uses `install_parse` (or `insert`) on the same tables).

```cpp
// take one element by path (without parsing the whole blob)
alx::variant v = alx::ser::deserer<...>::parse(blob, {"a", "0"}, alx::variant::def_val());
```

---

## 9. Factory and self-registration (`afactory.h`)

```cpp
// the abstract product
class shape { public: virtual ~shape() = default; virtual double area() const = 0; };

// the factory: create by name
using shape_factory = alx::factory<shape>;            // TYPE, Args...
shape* s = shape_factory::create("circle");           // nullptr when the name is not registered
shape_factory::enable("circle");
shape_factory::regist("circle", [] { return new circle(); });

// or have the implementation register itself
class circle : public alx::product<circle, shape> { /* ... */ };   // <IMPL, TYPE, Args...>
```

`product<IMPL, TYPE, Args...>` registers `IMPL` with the factory under its RTTI name (through `abi::__cxa_demangle` on GCC) during static initialization, and `create` looks it up under the same name. The name is the **fully qualified one** (the demangled result of `typeid(IMPL).name()`, with namespaces kept as they are; only the `class ` / `struct ` prefix is cut on the MSVC side) -- the library's own implementations all sit in the global scope, so an implementation's name is its class name.

---

## 10. The other facilities

### 10.1 `regex_ex` (`aregex_ex.h`)

A thin wrapper over `std::regex` that compiles at construction and reports a failure through `is_valid()`:

```cpp
alx::regex_ex re(R"(\d+)");
re.is_valid();
re.is_compliant("abc123");              // does the whole subject match
re.find("a1b2");                        // the first match
re.find_all("a1b2");                    // every match
re.match_group("2024-01-02");           // the groups (index 0 is the whole match)
re.match_group_all(...);
re.replace(str, "$1");  re.replace_all(...);
re.get_pattern();
```

Construction and copying are `noexcept` (a failed compile does not throw; `is_valid()` is the gate).

**The cost is unbounded, so it serves trusted input only**: `std::regex` has neither a step limit nor a callback point, and a perfectly legal pattern can still blow up on backtracking -- 30 `a`s against `(a+)+b` measured 165 s, doubling with every extra input character, and no time window can be inserted inside this call. When the pattern or the input comes from outside (a script, a proxy, a network), switch to alxcore's `regex_pcre2` (a step limit plus interruptible callouts; see `doc/core/api.md` §14).

### 10.2 `anyptr` (`aanyptr.h`)

A type-erased **owning handle**: the object it holds, the deleter and cloner of its type, and the reference count.

```cpp
alx::anyptr p = alx::anyptr_ex<my_type>::make(new my_type());
my_type* raw = alx::anyptr_ex<my_type>::as(p);      // nullptr when the type does not match
```

`anyptr_ex<T>` wraps a `T*` into an `anyptr` and keeps the type information with it; a `variant` can carry an arbitrary object this way, which is how host objects are passed to the script engine.

Each registered type also has a **type id**, a compile-time constant derived from the compiler's spelling of `T` (`hash::fnv_64::hash(__PRETTY_FUNCTION__)` / `__FUNCSIG__`):

```cpp
uint_64 id = alx::anyptr_ex<my_type>::rid;   // compile-time constant; the same T hashes alike across a build
uint_64 held = p.rid();                      // the handle's id, or 0 when it carries no record
```

The same `T` hashes alike across the translation units and the dynamic modules of one build, which is what `as<T>()` compares; matching never crosses builds (a different compiler or flags may spell `T` differently). The script engine keys its per-type name/summary/view table on this id.

### 10.3 The stream abstraction (`astream.h`)

```cpp
// output
alx::bytes buff;
alx::ostream_buff os(buff);
os << std::string("hello") << some_pod;     // append / append_ordinary
os.total();  os.flush();  os.reset();

// input (zero-copy)
alx::istream_buff is(alx::bytes_view(buff));
alx::bytes_view chunk = is.get(0, 5);
is.total();
```

`ostream` / `istream` are pure virtual interfaces; the concrete implementations (a file stream, a compressing stream) live in `astream_ex.h` of `alxcore`.

### 10.4 Type list (`atypelist.h`)

The compile-time `typelist::type_list<...>` and the metafunctions `index_of` / `value_at` / `length_of` / `append_on` and the rest. The type index table of `variant` is built on it; ordinary business code does not use it directly.

---

## 11. Encryption (`aaes.h`)

`aes_base` provides the algorithm core and the padding helpers, `aes<bits>` is the template base class, and the work modes derive from it:

```cpp
uint_8 key[32] = { /* ... */ };
uint_8 iv[16]  = { /* ... */ };

alx::aes_cbc<256> alg(key, iv);              // the bit size is a template parameter: 128 / 192 / 256
alx::bytes buf = plain;
alx::aes_cbc<256>::buf_padding(buf, alx::aes_base::PKCS7);   // pad up to a whole block
alg.encrypt(buf.data(), buf.size());                      // encrypt and decrypt in place

alg.reset();                                  // put the IV / counter back (start a new session)
```

The available modes (all templates instantiated on the bit size, `aes_ctr<256>` say): `aes_ecb` (no IV), `aes_cbc` (chained), `aes_ctr` (a stream, `encrypt`/`decrypt` are the same operation), `aes_gcm` (with an authentication tag).

The `PADDING` modes `NONE` / `PKCS7` / `ZEROS` / `ANSIX923` / `ISO10126` go with `buf_padding` / `buf_unpadding`; PKCS7, ANSIX923 and ISO10126 append a whole block when the buffer is already aligned (ZEROS appends nothing then).

The typical use of GCM (AAD first, then the ciphertext, the tag last):

```cpp
alx::aes_gcm<256> gcm(key, iv12);
gcm.start(aad);
gcm.encrypt(buf.data(), buf.size());
alx::bytes tag;
gcm.finish(tag);          // a 16-byte authentication tag; finish resets on its way out
```

`aes_gcm` inherits `protected` -- it exposes only `encrypt` / `decrypt` / `start` / `finish` / `reset`.

---

## 12. Digest and checksum (`averify.h`)

```cpp
alx::verify::list();                                        // the registered algorithm names
std::string hex = alx::verify::exec(alx::verify::SHA_256, data, len);
std::string hex2 = alx::verify::exec("sha_256", view);

// streaming: call hexdigest() OR bytedigest() once per message (each finalizes);
// call clear() before hashing another message
alx::verify* v = alx::verify::create(alx::verify::SHA_256);  // owned by the caller
v->update(chunk1);  v->update(chunk2);
std::string h = v->hexdigest();       // or: alx::bytes b = v->bytedigest();
delete v;
```

The two exits have different jobs, and each has a reason to exist:

- **`hexdigest()` faces outward and answers to the standards**: its value is character-for-character equal to the published vectors of the CRC RevEng catalogue and NIST FIPS 180-4 (all 22 registered algorithms have a vector in `gtest/alxbase/src/gt_averify.cpp`).
- **`bytedigest()` faces inward and makes no conversion at all** -- which is exactly why it exists: it hands back the raw dump of the digest words (for a CRC the one word of the storage width, so the hex form is **twice** as long as it; for SHA each 32-bit state word), usable as an integer / array of numbers right away (`acomm_ex`'s message checksum reads the first `uint_32`, `res_mng`'s path key the first `uint_64`). For the standard byte order use `hexdigest()`; folding a conversion into `bytedigest()` amounts to abolishing it.

The two describe one digest, and the conversion between them is pinned by `bytedigest_matches_hexdigest_word_order` (22 algorithms checked one by one against the published vectors, both exits verified).

Built-in types: `NO_CHECK`, `CRC_32`, `CRC_32C`, `SHA_1`, `SHA_256` (created by enum or by name).

### 12.1 HMAC (the keyed part of `averify.h`)

HMAC is a `verify` type that also takes a key: `update()` / `hexdigest()` / `bytedigest()` / `hardcal()` / `clear()` keep their meaning, and `init()` is the one addition.

```cpp
alx::hmac* mac = alx::hmac::create(alx::hmac::SHA_256);   // or create("hmac_sha_256")
mac->init("key");                                         // once per key; init() again to change it
mac->update(chunk1);  mac->update(chunk2);
std::string hex = mac->hexdigest();                       // the standard 32-byte MAC as 64 hex chars
mac->clear();                                             // ready for the next message, key unchanged
delete mac;
```

- The two exits follow verify's: `hexdigest()` is the standard big-endian octet string (the RFC 4231 vectors pin it), `bytedigest()` is the word dump in machine order.
- Keys longer than the hash's 64-byte block are hashed down to 32 bytes first, as RFC 2104 prescribes; an empty key is a key like any other.
- The model is `hmac_sha_256`; `hmac::list()` gives the registered names.
- The RFC 4231 vectors are pinned in `gtest/alxbase/src/gt_averify.cpp`.

---

## 13. Time (`adatetime.h`)

```cpp
alx::datetime now = alx::datetime::current();
alx::datetime t(2026, 9, 11, 12, 30, 0);
now.to_string();
alx::datetime later = now.add_seconds(60).add_milliseconds(500).add_microseconds(1);
alx::datetime timer;  timer.start();  timer.elapsed_ms();   // timing
```

`datetime` is based on `system_clock` (the wall clock, the same source as `to_time_t` / file times), `start()` takes the reference point again, and `elapsed_ms()` returns the milliseconds since it -- the typical use is timing between two points. Note that the wall clock can **jump** under NTP or a manual adjustment; for a strictly monotonic duration use `std::chrono::steady_clock` instead.

---

## 14. Hashing (`ahash.h`)

`alx::hash` has two layers:

- **hash sources** — a family of static classes `xx_yy` (`yy` = output width) that answer the primitive convention: `hash(const void*, size_t)`, `hash(uint_64)`, `is_hard()`, `is_constexpr()`. A source declares no result type and extends its input only with the `constexpr hash(const char*)` entry that the constexpr-capable classes carry (14.3).
- **`hash::func<Hash, Ret>`** — the constraint/adapter layer. It fixes the result type (both primitives must answer the caller-declared `Ret`) and makes the accepted input uniform (`const char*`, arithmetic types, `data()/size()` types). Everything a source is not asked to decide is settled here, and an unsupported input fails to compile here rather than inside a container.

A different source swaps in with one line at the call site: `using hash = alx::hash::fnv_64;`.

### 14.1 The constraint/adapter layer `hash::func<Hash, Ret>`

```cpp
using hash = alx::hash::auto_64;
const alx::uint_64 h = alx::hash::func<hash, alx::uint_64>::eval(key);
```

- `eval` accepts `const char*` (hashed up to the NUL), any arithmetic type up to 64 bits (by bit pattern, zero-extended: a narrow negative integer hashes by its bits, not its value), and any type with `data()`/`size()` (`std::string`, `bytes`, ...). Structures and plain pointers do not compile — the error fires in `func`, not in the map.
- `Ret` is the caller's declaration of the answer; `static_assert`s check both primitives return it, so a source whose primitives disagree (or are missing) fails at the wrapper, not at a call.
- The literal `0` resolves to the integer adapter (exact match), not to a null `const char*`: hash an empty string as `""`.
- Floating point hashes by raw bits: `0.0` and `-0.0` differ, and so do NaN payloads.

### 14.2 `ah_64` — the AES-accelerated 64-bit hash

```cpp
alx::uint_64 a = alx::hash::ah_64::hash(data, size);         // byte primitive
alx::uint_64 b = alx::hash::ah_64::hash((alx::uint_64) id);  // integer primitive
bool hw = alx::hash::ah_64::is_hard();                       // the effective path
```

- An AES-NI path (`AESENC` as a mixer) runs when the code was compiled with it **and** the CPU has AES; otherwise a scalar path answers. `is_hard()` reports which one is in use; `is_constexpr()` is false.
- `ALXLIB_AHASH_NO_HW=ON` compiles the scalar path only (the way to exercise it on a machine that has AES).
- The two primitive forms are independent: `ah_64::hash(x)` and `ah_64::hash(&x, 8)` answer different values. FNV's integer overload instead hashes the little-endian byte sequence (14.3).
- Measured (`tools/ahash_bench.cpp`, this machine): 1.9-2.6 ns for 0-4 B, 2.25-2.5 ns for 8-17 B, 3.3 ns (19.4 GB/s) at 64 B, 5.5 ns (46.2 GB/s) at 256 B, 17.5 ns (58.5 GB/s) at 1024 B.
- Collision checks: every base64 key of length 1-3 (266,304) and every hex key of length 1-5 (1,114,480) hashed collision-free; 1,000,000 deduplicated random keys per length 8/16/32/64/128 also collision-free.

### 14.3 FNV-1a (`fnv_32` / `fnv_64`)

- Standard FNV-1a with the fixed offset basis; `hash(const char*)` is `constexpr` and answers the same value as the runtime byte path for the same bytes, including bytes ≥ 0x80.
- The integer overload hashes the value's little-endian bytes, i.e. it equals the byte path over the same 8 bytes.
- `is_hard()` is false and `is_constexpr()` is true.
- Much slower than `ah_64` on long input (10-50x) and no stronger: use it as a reference or when a 32-bit width is wanted.

### 14.4 `wy_64` — the inline wyhash

```cpp
alx::uint_64 a = alx::hash::wy_64::hash(data, size);         // byte primitive
alx::uint_64 b = alx::hash::wy_64::hash((alx::uint_64) id);  // integer primitive
```

- Wang Yi's wyhash (final v4.3, seed 0, default secret), reimplemented and answer-identical to the reference on random inputs of every length class; the integer primitive is `wyhash64(x, 0)`. Public domain, no attribution duty; the credit stays in the header.
- **Entirely inline**: no CPU dispatch, no `.so` call. The 64x64→128 product uses `__uint128_t` where the compiler has it and the same-valued 32-bit decomposition elsewhere, so the answers do not depend on the target. The integer and byte forms are independent, like `ah_64`'s.
- Cost against `ah_64` (`tools/ahash_bench.cpp`): faster on short keys (0.7-0.9x at 0-16 B, parity through 64 B) and 1.2-1.65x slower from 127 B up, where `ah_64`'s AES path wins. This is the source to name when a hash container's keys are short and inline hashing matters; `auto_64` (the default) dispatches keys up to 64 B here.
- `is_hard()` and `is_constexpr()` are false. Collision evidence: the same exhaustive and 1M-key sweeps as `ah_64` (base64 and hex), collision-free.

### 14.5 `auto_64` — the default dispatch

```cpp
alx::uint_64 a = alx::hash::auto_64::hash(data, size);         // <= 64 B: wy_64, above: ah_64
alx::uint_64 b = alx::hash::auto_64::hash((alx::uint_64) id);  // wy_64's integer mix
```

- The split follows the measured crossover (`tools/ahash_bench.cpp`): `wy_64` wins or ties through 64 B; `ah_64`'s AES path wins from 65 B up (1.2-1.65x from 127 B). One compare per call, and the branch is perfectly predicted for the length distribution of a given map.
- **Answer scope**: keys of 64 B or less answer CPU-independently (pure software); a longer key answers whatever `ah_64`'s effective path answers, so a value can differ between an AES machine and a scalar one — correctness is unaffected, since a hash is only ever compared inside one process. `is_hard()` reports the long-key branch; `is_constexpr()` is false.
- **Default of `map_hash`** (`Hash = hash::auto_64`): wide-slot string keys are overwhelmingly short, so nearly every lookup takes the inline branch; the long branch keeps the AES throughput where keys are large.
- The dispatch itself is not quality-tested as a hash — each branch answers its source's already-gated values; `gt_ahash` pins the switch at 64/65 B and the integer route instead.

The 24 cases of `gtest/alxbase/src/gt_ahash.cpp` pin the vectors, the constexpr/runtime equality, the adapter semantics (bit patterns, zero literal, `data()/size()` types), the quality gates of both 64-bit sources and the dispatch seams.

---

## 15. Map containers (`amap.h` / `amap_std.h`)

**Family contract.** All five containers answer the same surface and semantics, so any one can take another's role at a call site (storage, speed and memory differ): `size` / `empty` / `clear` / `reserve` / `swap`, `find` / `contains` / `count` / `cannot_contain` / `value` / `peek`, `insert` / `emplace` / `try_emplace` / `operator[]`, `erase(key)` (0/1) / `erase(iterator)` (successor) / `take`, `begin` / `end` / `cbegin` / `cend`, copy / move, and construction from an `initializer_list`. `insert` and `emplace` overwrite a known key and answer an iterator; `try_emplace` keeps the first value and leaves its arguments untouched on a hit; `take` removes without releasing; `value(key, default)` never inserts (the default is a shared static); `peek` answers a pointer or `nullptr`; `cannot_contain` answers `true` only when the key is certainly absent — `false` never proves presence (exact on the ordered and std-backed maps, structural on `map_hash` and `map_read`); `reserve` is a capacity hint, a no-op on `map_btree` and `map_std`. Iteration order is contractual only for `map_btree` (key order). Any insert or erase may invalidate iterators and references; overwriting a known key leaves them in place; a key must never be modified through an iterator. A throwing insert releases what it allocated and leaves the map's entries unchanged: `map_btree` reserves the nodes its split chain will consume before placing an entry, and a throw rolls the slot shift back (Key and Value moves must not throw). `IsOwnPtr` exists on every map; `Hash` only on the native maps; `base()` exists only on a non-owning std-backed adapter. No container synchronizes internally.

`alx::map_btree<Key, Value, IsOwnPtr = false>` is an ordered associative container: a subset of `std::map`'s interface, not a drop-in replacement. The storage is a high-fanout B-tree of fixed-size nodes (~512 B, fanout computed at compile time from `sizeof(value_type)`), so a lookup touches about one node per level and iteration walks entries in place. **`peek(key)`** answers a pointer to the stored value (`nullptr` when absent) instead of an iterator — `const Value*` on a const map, `Value*` otherwise — which is the form to use on a hot read path; the pointer follows the reference's lifetime (a new entry or an erase may invalidate it; overwriting a known key leaves it in place).

`alx::map_hash<Key, Value, IsOwnPtr = false, Hash = hash::auto_64>` is the unordered sibling (§15.2): the same interface and semantics, with iteration in no contractual order.

`alx::map_read<Key, Value, IsOwnPtr = false, Hash = hash::auto_64>` is the read-optimized sparse sibling (§15.3): flat open addressing over a dense one-byte tag array, twice to four times a dense map's memory, recommended for a finite element set built once and then read; iteration is in no contractual order.

`alx::map_ustd<Key, Value, IsOwnPtr = false>` and `alx::map_std<Key, Value, IsOwnPtr = false>` are std-backed adapters (§15.5): `std::unordered_map` / `std::map` storage behind the same interface and semantics as `map_hash` / `map_btree` (`insert` and `emplace` overwrite a known key, `try_emplace` keeps the first value, `take`, `value`, `peek`), `IsOwnPtr` included, no `Hash` parameter (`std::hash` / `std::less`); `reserve` exists on both, a no-op on `map_std`. Their purpose is a backend a container choice can be swapped to without touching call sites.

### 15.1 Basic use

```cpp
#include "amap.h"

alx::map_btree<std::string, int> m;
m.insert("a", 1);                       // insert or overwrite -- a known key is never rejected
m["b"] = 2;                             // default-constructs the value when absent
m.insert(std::make_pair(std::string("c"), 3));
for (const auto& e : m) { /* key order */ }
alx::map_btree<std::string, int>::iterator it = m.find("b");
m.erase("a");
```

The family contract above is the interface; on this map copy is O(n) (the sorted source is appended in one pass), move construction is O(1), and move assignment first releases the target's old entries. No `at`, no internal synchronization.

Semantics that differ from `std::map`:

- **insert_or_assign**: a known key is overwritten; `insert` answers the iterator, not a `{iterator, bool}` pair. An `emplace` on a known key overwrites the stored value too — the construction is paid either way.
- **`value_type` is `std::pair<Key, Value>`** — the key is not const. Writing through `it->first` compiles and breaks the ordering invariant; a key must not be modified once inserted.
- **Invalidation is wider**: inserting a new entry or erasing shifts entries inside a node and moves them between nodes when a split or merge fires, so both invalidate iterators and references/pointers into entries. Overwriting a known key leaves the entries in place: a plain map keeps the pointed-to object, while an owning map deletes the replaced pointee — and with it every reference to the old value (`varmap::value()` included).
- `erase(iterator)` answers a valid successor, but finds it again by key after the rebalance: one key copy plus one lookup. Use `erase(key)` when the successor is not needed.
- Key and mapped type must be default constructible, copyable and movable, and their moves must not throw (an insert moves entries in place); `Key` is ordered by `operator<`. Iteration is in key order.

**Exception path**: a throw from the entry's construction leaves the map unchanged (an owning map releases the clone it made, and the slot shift is rolled back); an overwrite builds its fresh value before touching the stored one, so a throwing copy leaves the stored value as it was; the nodes the split chain will consume are reserved before the entry is placed, so a failed reservation releases its spares and rethrows with the map unchanged too. None of these paths leaks or deletes twice, and the map is reusable.

An optional third template argument turns pointer ownership on (the default is off):

```cpp
alx::map_btree<std::string, Widget*, true> owned;   // the map owns its Widgets
```

With `IsOwnPtr = true` the mapped type must be a pointer: erase, clear and destruction delete the pointee; a copy deep-copies it (`new Widget(*p)` on the static type, so the pointee must be copy-constructible, and a null pointer stays null); insert/emplace delete the pointer an overwritten key held; `try_emplace` leaves a known key — and its argument — entirely alone. `take(key)` removes the entry and hands its value over -- the pointer to the caller undeleted on the container, the moved-out value itself on `varmap` / `json_object` (an absent key answers a default value). Whether insert clones or adopts follows the value argument's category: an lvalue `Value` or entry is copied — an owning map clones the pointee and the caller keeps its own pointer — while an rvalue one is adopted and its source pointer is left null. `emplace`, though, adopts whatever pointer it is constructed with, so handing it a pointer another owner still holds is a double free. The `Value&` that `operator[]` returns is not intercepted: assigning a pointer through it does not delete the old pointee, so use `insert` to replace one. `varmap` / `json_object` are built on this mode.

### 15.2 Unordered map (`map_hash`)

`alx::map_hash<Key, Value, IsOwnPtr = false, Hash = hash::auto_64>` is the unordered sibling, with the same interface and semantics as `map_btree` (insert overwrites, `try_emplace` keeps the first value, `erase(iterator)` answers the successor, `take`, `value(key, default)`); its `reserve` preallocates for a known size. Its `cannot_contain` is a structural probe: the linear block compares keys, while the bucket and two-zone shapes answer from slot flags and hash fragments, so a `false` there can mean "not proven absent" rather than "present".

```cpp
#include "amap.h"

alx::map_hash<std::string, int> h;
h.reserve(1024);                        // room for 1024 entries without a rehash
h.insert("a", 1);                       // insert or overwrite -- a known key is never rejected
h["b"] = 2;
for (const auto& e : h) { /* position order: an implementation detail, never promised */ }
```

How it differs:

- **`peek(key)` is the fast read**: `const Value*` / `Value*`, `nullptr` when absent, no 40-byte iterator and no `end()` comparison. The probe behind it is the same one `find` uses, forced inline so a call site inside the `.so` does not pay an out-of-line call; the pointer follows the reference's lifetime.
- **The storage climbs a ladder**: a map starts as four slots scanned in order with no hash, the fifth entry promotes it to a bucket table (a hash picks a bucket of four slots, a full bucket doubles the table), and past 16 buckets it becomes two zone arrays with 4-entry chains. The linear block, a bucket and a chain each bound a scan to four key comparisons; the linear block pays no hash, every other shape pays one. `clear()` returns a map to the linear shape and keeps its four-slot block for reuse; a shape never moves back down on its own.
- **Invalidation is wider**: a new entry can demote entries between the two slot zones and a growth rebuilds the table, so a new entry or an erase may invalidate iterators and references; overwriting a known key leaves them in place. No `reserve` in the middle of an iteration.
- **The `Hash` argument must keep its low and high 32-bit halves independent** — the low half homes an entry and the high half places it after a demotion, and the bucket index mixes both halves, so a hash with one constant half still spreads (a hash equal for every key remains a contract violation and degenerates). `hash::auto_64` (the default) and its two sources carry the requirement; `fnv_64` shares the interface but not the quality gate behind the second segment.
- **A pointer `Key` is stored, compared and hashed by address**, so a `const char*` key compares pointers and is almost never what is meant; use `std::string`. A floating-point NaN key never equals itself and cannot be found — contract, not defended.
- **`cannot_contain(key)` is a one-sided probe**: in the linear block it compares the keys (an exact answer after at most four), in the bucket and two-zone shapes it is structural (slot flags and a six-bit hash fragment, no key comparison). `true` means the key is certainly absent; `false` means only "not proven absent" — never read it as presence, ask `contains` when the answer matters. The same fragment lets `find` and the insert probe skip the key comparison when it differs (about 63 of 64 mod conflicts).
- **Storage is built lazily**: a constructed map allocates nothing; the first insert allocates the four-slot block, and only the fifth entry builds a table. `reserve(n)` with n ≤ 4 just ensures that block; with n > 4 it builds the two-zone table directly (a bucket table cannot promise a growth-free fill), which is what to call before a known-size bulk fill — the rebuild-on-growth is the one phase where this container loses to `std::unordered_map`.
- The same `IsOwnPtr` ownership contract as `map_btree` applies (third template argument), and the same `value_type` caveat: the key is not const, but must not be modified once inserted.

### 15.3 Read-optimized sparse hash map (`map_read`)

`alx::map_read<Key, Value, IsOwnPtr = false, Hash = hash::auto_64>` is the full map interface -- insert/erase/emplace/`try_emplace`/`operator[]`/`take`/`find`/`contains`/`count`/`value`/`peek`/`size`/iteration/copy/move/swap/`reserve` -- deliberately lopsided towards lookup.

```cpp
#include "amap.h"

alx::map_read<std::string, int> r;
r.insert("a", 1);                    // the same semantics as map_hash (insert overwrites)
if (const int* v = r.peek("a")) { /* the hot read */ }
```

How it differs:

- **A read is one hash, one tag byte, and a key compare only on a fingerprint match**: the table is flat open addressing, its slots carry a 1-byte tag (0 = empty, otherwise a seven-bit fingerprint of the hash) packed in a separate array, so 64 tags share a cache line and a miss usually stops at the first one. `peek` is force-inlined; there is no iterator and no `end()` comparison on the read path.
- **Sparse by design**: the capacity is a power of two, and live entries plus tombstones stay within [1/4, 1/2] of it -- an insert that would take the sum past 1/2 doubles the table, and a key-erase that leaves the tombstones outnumbering the live entries rehashes them away (to a power of two of twice the live count, so live entries land in the same band). That costs twice to four times the memory of a dense map -- the band is where read speed and memory trade -- and the type is recommended for a finite element set that is built once and then read.
- **Writes are plain open addressing with tombstones**: an erased slot keeps a tag the probe skips at the same cost as a fingerprint mismatch, and a later insert reuses it, so `erase` costs one probe and `erase(iterator)` answers the next occupied slot -- a conditional delete during iteration never meets an entry twice. Growth counts live entries plus tombstones against half the capacity, and a key erase whose tombstones outnumber the live entries rehashes, which clears them; an iterator erase never resizes, so a map drained that way keeps its slots for reuse until `clear()`. A growth or shrink rehash invalidates iterators and references; overwriting a known key leaves them in place, and an iterator erase never resizes. A pointer `Value`'s pointee is stable (the `IsOwnPtr` contract is `map_btree`'s).
- **Conversion is `conver<To>(src)`** (§15.4): `conver<map_read<std::string, int>>(u)` copies a std container (or any container with `begin`/`end`/`size`) into a fresh map, and `conver<To>(std::move(src))` moves the entries and empties the source.
- **Iteration order is an implementation detail**, as for `map_hash`. The `Hash` requirement is the same shape (`hash::func<Hash, uint_64>`; home from the low bits, fingerprint from the top seven), a pointer `Key` is stored/compared/hashed by address, and no internal synchronization.

### 15.4 Converting between containers (`amap_std.h`)

`alx::conver<To>(src)` builds a fresh `To` from another container's entries. Either side may be a std container or one of the map containers, and the source only needs `begin`, `end`, `size` (and `clear` on the move form) — `std::vector<std::pair<Key, Value>>` works too. The target is a template argument, so nothing has to be guessed from a return type.

```cpp
#include "amap_std.h"

alx::map_btree<std::string, int> m = alx::conver<alx::map_btree<std::string, int>>(s);   // std::map -> btree
alx::map_hash<std::string, int>  h = alx::conver<alx::map_hash<std::string, int>>(u);    // unordered -> hash
alx::map_read<std::string, int>  r = alx::conver<alx::map_read<std::string, int>>(u);    // unordered -> read
std::unordered_map<std::string, int> u2 = alx::conver<std::unordered_map<std::string, int>>(r);  // read -> unordered
alx::map_read<std::string, int>  r2 = alx::conver<alx::map_read<std::string, int>>(std::move(r)); // move, r is emptied
```

- The copy form takes `const From&`; the move form takes a non-const rvalue, moves every key and value and clears the source. A std container's key is `const Key`, so it is copied even on the move path.
- Both sides must be plain (non-owning) containers: the conversion hands a raw pointer over as a pointer value, so an owning map on either side would leave its pointees owned twice and is a compile-time error — detach or consume it first.
- `conver` sizes the targets it holds a capacity overload for (`map_hash`, `map_read`, `std::unordered_map`); every other target takes the no-op path (the ordered maps' `reserve` is a no-op, and the adapters convert through `base()`). The conversion machinery stays in this header; `amap.h` itself carries the std-backed adapters (§15.5) and therefore `<map>` / `<unordered_map>`.
- A hash target defaults its `Hash`; name it in the type argument when another is wanted (`alx::conver<alx::map_hash<std::string, int, false, MyHash>>(u)`). The ordered target needs `Key` ordered by `operator<`.

The benchmarks are in `doc/base/design.md` §13: `map_btree` against `std::map` (iteration 2-20x faster; the narrow slot wins throughout; erase-heavy churn is the weak spot), `map_hash` against `std::unordered_map`, and `map_read` against the direct-array ceiling, the bare hash, `map_hash` and `std::unordered_map` (`map_bench --read`).

### 15.5 std-backed adapters (`map_ustd` / `map_std`)

`alx::map_ustd<Key, Value, IsOwnPtr = false>` and `alx::map_std<Key, Value, IsOwnPtr = false>` put the family surface over `std::unordered_map` / `std::map`. To a user they are family maps -- `insert`/`emplace` overwrite a known key and answer an iterator, `try_emplace` leaves a known key untouched, `take` removes without releasing, `value(key, default)` reads without inserting, `cannot_contain` answers exactly -- and the std container is only the storage: the base is private, and the public section is exactly the surface a family map offers. They add no data members, so a move or swap is the base's, and a plain copy is the base's copy. `IsOwnPtr` carries map_btree's ownership contract (a copy clones every pointee, insert-by-copy clones, insert-by-move adopts with the source pointer left null, `emplace` adopts, erase/clear/destruction delete, and `take` hands the pointer over undeleted). They take no `Hash` parameter (`std::hash` / `std::less`), and both have `reserve` (`map_std`'s is a no-op). Iteration order is the std container's (unordered / key order), not contractual.

`base()` is the one std view -- mutable and const -- and it exists only on a non-owning adapter: a raw std view of an owning map would let the caller hand in pointers the map later deletes.

```cpp
alx::map_ustd<std::string, int> m;
m.insert("a", 1);
std::unordered_map<std::string, int> out = m.base();   // copy out
out["b"] = 2;
m.base() = std::move(out);                             // move a whole table in
std::unordered_map<std::string, int> moved = std::move(m.base());  // move out; m stays valid, unspecified
```

- Conversion is a whole-table copy or move through `base()`, never a per-entry re-insertion; `conver` is not the path here (it still accepts an adapter as a source, since the surface has `begin`/`end`/`size`).
- `value_type` is the std container's `std::pair<const Key, Value>` -- the key is const, unlike the family. The family contract already forbids modifying a key, so the difference only turns a forbidden write into a compile error.
- `std::move(m.base())` leaves the adapter valid but unspecified (normally empty); do not read it before assigning or clearing.
- No `at`, no `bucket_*`, no own iteration contract, no internal synchronization.

---
