/* configuration of tcc for the b4 machine (this replaces ./configure) */
#define TCC_VERSION "0.9.28rc"
#define TCC_TARGET_B4 1
#define ONE_SOURCE 1
#define CONFIG_TCC_STATIC 1
#define CONFIG_TCC_PREDEFS 1
#define CONFIG_TCC_BACKTRACE 0
#define CONFIG_TCC_BCHECK 0
#define CONFIG_TCC_SEMLOCK 0
#define TCC_USING_DOUBLE_FOR_LDOUBLE 1
#define TCC_LIBTCC1 ""   /* it is in libc.a */
#ifdef __b4__
# define CONFIG_TCCDIR "/usr/lib"
# define CONFIG_TCC_SYSINCLUDEPATHS "/usr/include"
# define CONFIG_TCC_LIBPATHS "/usr/lib:/lib"
#else
/* the cross compiler finds the tree next to itself */
# define CONFIG_TCC_SYSINCLUDEPATHS "{B}/include" PATHSEP "{B}/tcc/include"
# define CONFIG_TCC_LIBPATHS "{B}/lib"
#endif
