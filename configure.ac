AC_INIT([qdos-gcc-extra-tools], [0.1])
AC_CONFIG_SRCDIR([qdos-as.cpp])

AC_LANG([C++])
AC_PROG_CXX

AS_IF([test "$EXEEXT" = .exe && test -z "$LDFLAGS"], [
    LDFLAGS="-static -s"
])

AC_CHECK_HEADERS([unistd.h], [], [
    AC_MSG_FAILURE([unistd.h is required to build the assembler wrapper])
])
AC_CHECK_FUNCS([getopt], [], [
    AC_MSG_FAILURE([getopt is required to build the assembler wrapper])
])

AC_CONFIG_FILES([Makefile])
AC_OUTPUT
