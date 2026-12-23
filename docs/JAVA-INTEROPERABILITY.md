# Java Interoperability Strategy (Planned)

Java interoperability is an **optional future runtime integration layer**, not a mandatory dependency for the C++20 `attoc` compiler.

## Planned Architecture

1. **C ABI Boundary**: Expose AttoLang compiled functions with stable C linkage (`extern "C"`) using `int64_t`, `double`, `bool`, and UTF-8 `const char*`.
2. **JNI Bridge (`runtime/jni_bridge`)**: Optional shared library linking against JDK `jni.h` to invoke JVM static methods from AttoLang programs and return primitive/string results.
3. **Verification Requirement**: No Java interoperability calls will be marked implemented until a real JDK build and JNI integration test suite execute cleanly.
