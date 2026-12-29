/* workshop_types.h — types for Module R4
 *
 * Load this file with File > Parse C Source. It describes how Rust 1.100
 * stores the values in workshop. The names of the methods are ours, because
 * the binary doesn't have any.
 */

/* &str: text without a zero byte at the end (Module R2) */
struct RustStr {
    char *ptr;
    unsigned long len;
};

/* The vtable of a tool. The first three fields are the same for every trait. */
struct ToolVtable {
    void *drop;
    unsigned long size;
    unsigned long align;
    struct RustStr (*name)(void *self);
    long (*apply)(void *self, long value);
    unsigned int (*cost)(void *self);
};

/* Box<dyn Tool>: the object, and the vtable for its type */
struct BoxDynTool {
    void *data;
    struct ToolVtable *vtable;
};

/* A pair of return values. It comes back in RAX and EDX. */
struct RunResult {
    long value;
    unsigned int cost;
};
