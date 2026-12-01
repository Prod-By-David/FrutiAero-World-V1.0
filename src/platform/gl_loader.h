/* FrutiAero World HD - minimal OpenGL 3.3 core loader (pure C).
 *
 * Declares only the GL types, constants and entry points the renderer needs, so no system GL header,
 * glad or GLEW is required. Functions are resolved at run time through the platform's getProcAddress
 * (glfwGetProcAddress in this project).
 */
#ifndef FRUTI_GL_LOADER_H
#define FRUTI_GL_LOADER_H

#include <stddef.h>

#ifdef _WIN32
#define FRUTI_APIENTRY __stdcall
#else
#define FRUTI_APIENTRY
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef unsigned int GLbitfield;
typedef int GLint;
typedef int GLsizei;
typedef unsigned char GLboolean;
typedef unsigned char GLubyte;
typedef float GLfloat;
typedef char GLchar;
typedef ptrdiff_t GLsizeiptr;

#define GL_FALSE 0
#define GL_TRUE 1
#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_DEPTH_BUFFER_BIT 0x00000100
#define GL_DEPTH_TEST 0x0B71
#define GL_CULL_FACE 0x0B44
#define GL_BLEND 0x0BE2
#define GL_ONE 1
#define GL_SRC_ALPHA 0x0302
#define GL_ONE_MINUS_SRC_ALPHA 0x0303
#define GL_LEQUAL 0x0203
#define GL_TRIANGLES 0x0004
#define GL_UNSIGNED_INT 0x1405
#define GL_UNSIGNED_BYTE 0x1401
#define GL_FLOAT 0x1406
#define GL_ARRAY_BUFFER 0x8892
#define GL_ELEMENT_ARRAY_BUFFER 0x8893
#define GL_STATIC_DRAW 0x88E4
#define GL_STREAM_DRAW 0x88E0
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82
#define GL_TEXTURE_2D 0x0DE1
#define GL_TEXTURE0 0x84C0
#define GL_TEXTURE1 0x84C1
#define GL_RGBA 0x1908
#define GL_RGBA8 0x8058
#define GL_LINEAR 0x2601
#define GL_TEXTURE_MIN_FILTER 0x2801
#define GL_TEXTURE_MAG_FILTER 0x2800
#define GL_TEXTURE_WRAP_S 0x2802
#define GL_TEXTURE_WRAP_T 0x2803
#define GL_CLAMP_TO_EDGE 0x812F
#define GL_FRAMEBUFFER 0x8D40
#define GL_RENDERBUFFER 0x8D41
#define GL_COLOR_ATTACHMENT0 0x8CE0
#define GL_DEPTH_ATTACHMENT 0x8D00
#define GL_DEPTH_COMPONENT24 0x81A6
#define GL_FRAMEBUFFER_COMPLETE 0x8CD5
#define GL_VERSION 0x1F02
#define GL_RENDERER 0x1F01

/* X(return type, name, (arguments)) */
#define FRUTI_GL_FUNCS(X)                                                                                    \
    X(void, glClear, (GLbitfield mask))                                                                      \
    X(void, glClearColor, (GLfloat r, GLfloat g, GLfloat b, GLfloat a))                                      \
    X(void, glViewport, (GLint x, GLint y, GLsizei w, GLsizei h))                                            \
    X(void, glEnable, (GLenum cap))                                                                          \
    X(void, glDisable, (GLenum cap))                                                                         \
    X(void, glBlendFunc, (GLenum sfactor, GLenum dfactor))                                                   \
    X(void, glDepthMask, (GLboolean flag))                                                                   \
    X(void, glDepthFunc, (GLenum func))                                                                      \
    X(void, glDrawElements, (GLenum mode, GLsizei count, GLenum type, const void* indices))                  \
    X(void, glDrawArrays, (GLenum mode, GLint first, GLsizei count))                                         \
    X(void, glGenTextures, (GLsizei n, GLuint * textures))                                                   \
    X(void, glBindTexture, (GLenum target, GLuint texture))                                                  \
    X(void, glTexImage2D, (GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height,  \
                           GLint border, GLenum format, GLenum type, const void* pixels))                    \
    X(void, glTexParameteri, (GLenum target, GLenum pname, GLint param))                                     \
    X(void, glDeleteTextures, (GLsizei n, const GLuint* textures))                                           \
    X(const GLubyte*, glGetString, (GLenum name))                                                            \
    X(void, glActiveTexture, (GLenum texture))                                                               \
    X(GLuint, glCreateShader, (GLenum type))                                                                 \
    X(void, glShaderSource, (GLuint shader, GLsizei count, const GLchar* const* string, const GLint* length)) \
    X(void, glCompileShader, (GLuint shader))                                                                \
    X(void, glGetShaderiv, (GLuint shader, GLenum pname, GLint * params))                                    \
    X(void, glGetShaderInfoLog, (GLuint shader, GLsizei bufSize, GLsizei * length, GLchar * infoLog))        \
    X(void, glDeleteShader, (GLuint shader))                                                                 \
    X(GLuint, glCreateProgram, (void))                                                                       \
    X(void, glAttachShader, (GLuint program, GLuint shader))                                                 \
    X(void, glLinkProgram, (GLuint program))                                                                 \
    X(void, glGetProgramiv, (GLuint program, GLenum pname, GLint * params))                                  \
    X(void, glGetProgramInfoLog, (GLuint program, GLsizei bufSize, GLsizei * length, GLchar * infoLog))      \
    X(void, glDeleteProgram, (GLuint program))                                                               \
    X(void, glUseProgram, (GLuint program))                                                                  \
    X(GLint, glGetUniformLocation, (GLuint program, const GLchar* name))                                     \
    X(void, glUniform1i, (GLint location, GLint v0))                                                         \
    X(void, glUniform1f, (GLint location, GLfloat v0))                                                       \
    X(void, glUniform2f, (GLint location, GLfloat v0, GLfloat v1))                                           \
    X(void, glUniform3f, (GLint location, GLfloat v0, GLfloat v1, GLfloat v2))                               \
    X(void, glUniform4f, (GLint location, GLfloat v0, GLfloat v1, GLfloat v2, GLfloat v3))                   \
    X(void, glUniformMatrix4fv, (GLint location, GLsizei count, GLboolean transpose, const GLfloat* value))  \
    X(void, glGenVertexArrays, (GLsizei n, GLuint * arrays))                                                 \
    X(void, glBindVertexArray, (GLuint array))                                                               \
    X(void, glDeleteVertexArrays, (GLsizei n, const GLuint* arrays))                                         \
    X(void, glGenBuffers, (GLsizei n, GLuint * buffers))                                                     \
    X(void, glBindBuffer, (GLenum target, GLuint buffer))                                                    \
    X(void, glBufferData, (GLenum target, GLsizeiptr size, const void* data, GLenum usage))                  \
    X(void, glDeleteBuffers, (GLsizei n, const GLuint* buffers))                                             \
    X(void, glEnableVertexAttribArray, (GLuint index))                                                       \
    X(void, glVertexAttribPointer, (GLuint index, GLint size, GLenum type, GLboolean normalized,             \
                                    GLsizei stride, const void* pointer))                                    \
    X(void, glGenFramebuffers, (GLsizei n, GLuint * framebuffers))                                           \
    X(void, glBindFramebuffer, (GLenum target, GLuint framebuffer))                                          \
    X(void, glFramebufferTexture2D, (GLenum target, GLenum attachment, GLenum textarget, GLuint texture,     \
                                     GLint level))                                                           \
    X(void, glFramebufferRenderbuffer, (GLenum target, GLenum attachment, GLenum rbtarget, GLuint rb))       \
    X(GLenum, glCheckFramebufferStatus, (GLenum target))                                                     \
    X(void, glDeleteFramebuffers, (GLsizei n, const GLuint* framebuffers))                                   \
    X(void, glGenRenderbuffers, (GLsizei n, GLuint * renderbuffers))                                         \
    X(void, glBindRenderbuffer, (GLenum target, GLuint renderbuffer))                                        \
    X(void, glRenderbufferStorage, (GLenum target, GLenum internalformat, GLsizei width, GLsizei height))    \
    X(void, glDeleteRenderbuffers, (GLsizei n, const GLuint* renderbuffers))

#define FRUTI_DECLARE_GL(ret, name, args) \
    typedef ret(FRUTI_APIENTRY* PFN_##name) args; \
    extern PFN_##name name;
FRUTI_GL_FUNCS(FRUTI_DECLARE_GL)
#undef FRUTI_DECLARE_GL

typedef void* (*FrutiGLGetProc)(const char* name);

/* Resolves every entry point. Returns the number of functions that could not be found (0 = success). */
int fruti_gl_load(FrutiGLGetProc getProc);

#ifdef __cplusplus
}
#endif

#endif /* FRUTI_GL_LOADER_H */
