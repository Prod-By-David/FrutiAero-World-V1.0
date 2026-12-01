#include "platform/gl_loader.h"

#include <stdio.h>

#define FRUTI_DEFINE_GL(ret, name, args) PFN_##name name = NULL;
FRUTI_GL_FUNCS(FRUTI_DEFINE_GL)
#undef FRUTI_DEFINE_GL

int fruti_gl_load(FrutiGLGetProc getProc) {
    int missing = 0;
#define FRUTI_LOAD_GL(ret, name, args)                                  \
    name = (PFN_##name)getProc(#name);                                  \
    if (!name) {                                                        \
        fprintf(stderr, "[gl] missing OpenGL entry point: %s\n", #name); \
        ++missing;                                                      \
    }
    FRUTI_GL_FUNCS(FRUTI_LOAD_GL)
#undef FRUTI_LOAD_GL
    return missing;
}
