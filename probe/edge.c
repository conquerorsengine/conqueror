// Boxes with a grey checker seen from many sides: every pixel must stay grey, also at the edges of the triangles (quads that are only partly covered)
#define GL_GLEXT_PROTOTYPES
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static GLuint sh(GLenum t, const char* s) { GLuint x = glCreateShader(t); glShaderSource(x, 1, &s, 0); glCompileShader(x); GLint ok; glGetShaderiv(x, GL_COMPILE_STATUS, &ok); if (!ok) { char l[2000]; glGetShaderInfoLog(x, 2000, 0, l); puts(l); exit(1); } return x; }
int main(int c, char** v)
{
    EGLDisplay d = eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, 0); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_API);
    EGLint ca[] = { EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT, EGL_NONE }; EGLConfig cf; EGLint n; eglChooseConfig(d, ca, &cf, 1, &n);
    EGLint xa[] = { EGL_CONTEXT_MAJOR_VERSION, 4, EGL_CONTEXT_MINOR_VERSION, 5, EGL_NONE }; EGLContext x = eglCreateContext(d, cf, 0, xa); eglMakeCurrent(d, 0, 0, x);
    printf("%s | %s\n", glGetString(GL_RENDERER), glGetString(GL_VERSION));
    enum { S = 256, T = 64, W = 1024, H = 640 }; static unsigned char p[S * T * 4], q[W * H * 4];
    for (int i = 0; i < S * T; i++) { int g = (((i % S) / 32 + (i / S) / 32) & 1) ? 240 : 18; p[i * 4] = p[i * 4 + 1] = p[i * 4 + 2] = g; p[i * 4 + 3] = 255; }
    const char* vs = "#version 450\nout vec2 u; uniform vec4 cam; void main(){ int f=gl_VertexID/6, k=gl_VertexID%6; int box=f/6; f%=6;"
        "vec2 a=vec2[6](vec2(0,0),vec2(1,0),vec2(1,1),vec2(0,0),vec2(1,1),vec2(0,1))[k]; vec3 q; float s=float(f&1); if(f<2) q=vec3(a,s); else if(f<4) q=vec3(a.x,s,a.y); else q=vec3(s,a); u=a;"
        "q=(q-0.5)*vec3(8.0,0.9,0.25); q.x+=float(box%7)*9.0-27.0; q.z+=float(box/7)*3.0-12.0; q.y+=1.0;"
        "float cy=cos(cam.x),sy=sin(cam.x),cp=cos(cam.y),sp=sin(cam.y); q=vec3(q.x*cy-q.z*sy,q.y,q.x*sy+q.z*cy); q=vec3(q.x,q.y*cp-q.z*sp,q.y*sp+q.z*cp); q.z-=cam.z;"
        "gl_Position=vec4(q.x*1.8*0.625,q.y*1.8,(-q.z*1.0002-0.2),-q.z);}";
    const char* fs = "#version 450\nin vec2 u; out vec4 o; layout(binding=0) uniform sampler2D t; uniform vec4 cam; void main(){ o=vec4(texture(t,u,cam.w).rgb,1); }";
    GLuint pr = glCreateProgram(); glAttachShader(pr, sh(GL_VERTEX_SHADER, vs)); glAttachShader(pr, sh(GL_FRAGMENT_SHADER, fs)); glLinkProgram(pr); glUseProgram(pr);
    GLuint va, fb, rt, db; glCreateVertexArrays(1, &va); glBindVertexArray(va); glCreateTextures(GL_TEXTURE_2D, 1, &rt); glTextureStorage2D(rt, 1, GL_RGBA8, W, H); glCreateRenderbuffers(1, &db); glNamedRenderbufferStorage(db, GL_DEPTH_COMPONENT32F, W, H);
    glCreateFramebuffers(1, &fb); glNamedFramebufferTexture(fb, GL_COLOR_ATTACHMENT0, rt, 0); glNamedFramebufferRenderbuffer(fb, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, db); glBindFramebuffer(GL_FRAMEBUFFER, fb); glViewport(0, 0, W, H); glEnable(GL_DEPTH_TEST); glClearColor(.5, .5, .5, 1);
    GLuint t; glCreateTextures(GL_TEXTURE_2D, 1, &t); glTextureStorage2D(t, 9, GL_RGBA8, S, T); glTextureSubImage2D(t, 0, 0, 0, S, T, GL_RGBA, GL_UNSIGNED_BYTE, p); glGenerateTextureMipmap(t);
    glTextureParameteri(t, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glBindTextureUnit(0, t);
    for (int an = 1; an <= 16; an *= 2) for (int bias = 0; bias < 2; bias++)
    {
        glTextureParameterf(t, GL_TEXTURE_MAX_ANISOTROPY, an); int bad = 0, worst = 0, views = 0, shown = 0;
        for (float yaw = 0; yaw < 3.1f; yaw += 0.52f) for (float pitch = 0.1f; pitch < 1.5f; pitch += 0.35f)
        {
            glUniform4f(glGetUniformLocation(pr, "cam"), yaw, pitch, 45, bias ? -0.6f : 0.0f); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT); glDrawArrays(GL_TRIANGLES, 0, 36 * 56); glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, q); views++;
            for (int i = 0; i < W * H; i++) { int a = q[i * 4], b = q[i * 4 + 1], e = q[i * 4 + 2], hi = a > b ? a : b, lo = a < b ? a : b; hi = e > hi ? e : hi; lo = e < lo ? e : lo; if (hi - lo > 2) { bad++; if (shown++ < 3) printf("   (%d,%d) %d %d %d\n", i % W, i / W, a, b, e); } if (hi - lo > worst) worst = hi - lo; }
        }
        printf("aniso %2d bias %d: %d coloured pixels in %d views, worst %d\n", an, bias, bad, views, worst);
    }
    return 0;
}
