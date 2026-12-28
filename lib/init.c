/* functions with attribute constructor and destructor */
typedef void (*fn)(void);
extern fn __init_array_start[], __init_array_end[];
extern fn __fini_array_start[], __fini_array_end[];

void __init(void)
{
    fn *p;
    for (p = __init_array_start; p < __init_array_end; p++)
        (*p)();
}

void __fini(void)
{
    fn *p;
    for (p = __fini_array_end; p > __fini_array_start; )
        (*--p)();
}
