// A grey texture seen at a flat angle with anisotropic filtering: every pixel must stay grey. Counts the ones that do not (llvmpipe) and compares with 64 samples
#define GL_GLEXT_PROTOTYPES
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static GLuint sh(GLenum t, const char* s) { GLuint x = glCreateShader(t); glShaderSource(x, 1, &s, 0); glCompileShader(x); GLint ok; glGetShaderiv(x, GL_COMPILE_STATUS, &ok); if (!ok) { char l[2000]; glGetShaderInfoLog(x, 2000, 0, l); puts(l); exit(1); } return x; }
int main(int c, char** v)
{
    EGLDisplay d = eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, 0); eglInitialize(d, 0, 0); eglBindAPI(EGL_OPENGL_API);
    EGLint ca[] = { EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT, EGL_NONE }; EGLConfig cf; EGLint n; eglChooseConfig(d, ca, &cf, 1, &n);
    EGLint xa[] = { EGL_CONTEXT_MAJOR_VERSION, 4, EGL_CONTEXT_MINOR_VERSION, 5, EGL_NONE }; EGLContext x = eglCreateContext(d, cf, 0, xa); eglMakeCurrent(d, 0, 0, x);
    printf("%s | %s\n", glGetString(GL_RENDERER), glGetString(GL_VERSION));
    enum { S = 256, T = 64, W = 1024, H = 512 }; static unsigned char p[S * T * 4], q[W * H * 4];
    for (int i = 0; i < S * T; i++) { int g = (((i % S) / 32 + (i / S) / 32) & 1) ? 240 : 18; p[i * 4] = p[i * 4 + 1] = p[i * 4 + 2] = g; p[i * 4 + 3] = 255; }
    GLenum f[] = { GL_RGBA8, GL_COMPRESSED_RGB_S3TC_DXT1_EXT, GL_COMPRESSED_RGBA_S3TC_DXT5_EXT, GL_COMPRESSED_RGBA_BPTC_UNORM }; const char* fn[] = { "RGBA8", "DXT1", "DXT5", "BC7" };
    const char* vs = "#version 450\nout vec2 u; uniform float tilt; void main(){ vec2 a=vec2((gl_VertexID<<1)&2,gl_VertexID&2); u=a; gl_Position=vec4(a*2-1,0,1);}";
    const char* fs = "#version 450\nin vec2 u; out vec4 o; layout(binding=0) uniform sampler2D t; uniform float tilt; uniform int mode; void main(){ vec2 a=vec2(u.x-0.5,1.0)/(u.y*0.98+tilt); if(mode==1) a=mat2(0.8,0.6,-0.6,0.8)*a; o=vec4(texture(t,a*vec2(2.0,6.0),-0.5*float(mode)).rgb,1); }";
    GLuint pr = glCreateProgram(); glAttachShader(pr, sh(GL_VERTEX_SHADER, vs)); glAttachShader(pr, sh(GL_FRAGMENT_SHADER, fs)); glLinkProgram(pr); glUseProgram(pr);
    GLuint va, fb, rt; glCreateVertexArrays(1, &va); glBindVertexArray(va); glCreateTextures(GL_TEXTURE_2D, 1, &rt); glTextureStorage2D(rt, 1, GL_RGBA8, W, H); glCreateFramebuffers(1, &fb); glNamedFramebufferTexture(fb, GL_COLOR_ATTACHMENT0, rt, 0); glBindFramebuffer(GL_FRAMEBUFFER, fb); glViewport(0, 0, W, H);
    for (int k = 0; k < 4; k++)
    {
        GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t); static unsigned char m[S * T * 4]; memcpy(m, p, sizeof m);
        for (int l = 0, w = S, h = T; l < 9; l++) { glTexImage2D(GL_TEXTURE_2D, l, f[k], w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, m); int nw = w > 1 ? w / 2 : 1, nh = h > 1 ? h / 2 : 1;
            for (int y = 0; y < nh; y++) for (int x2 = 0; x2 < nw; x2++) for (int ch = 0; ch < 4; ch++) { int sx = w > 1 ? 2 : 1, sy = h > 1 ? 2 : 1, sum = 0; for (int yy = 0; yy < sy; yy++) for (int xx = 0; xx < sx; xx++) sum += m[((y * sy + yy) * w + x2 * sx + xx) * 4 + ch]; m[(y * nw + x2) * 4 + ch] = sum / (sx * sy); } w = nw; h = nh; }
        glTextureParameteri(t, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glBindTextureUnit(0, t);
        for (int mode = 0; mode < 2; mode++) for (float tilt = 0.004f; tilt < 0.6f; tilt *= 5.0f) for (int an = 1; an <= 16; an *= 2)
        {
            glTextureParameterf(t, GL_TEXTURE_MAX_ANISOTROPY, an); glUniform1f(glGetUniformLocation(pr, "tilt"), tilt); glUniform1i(glGetUniformLocation(pr, "mode"), mode);
            glDrawArrays(GL_TRIANGLES, 0, 3); glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, q);
            int bad = 0, worst = 0; for (int i = 0; i < W * H; i++) { int a = q[i * 4], b = q[i * 4 + 1], e = q[i * 4 + 2], hi = a > b ? a : b, lo = a < b ? a : b; hi = e > hi ? e : hi; lo = e < lo ? e : lo; if (hi - lo > 2) bad++; if (hi - lo > worst) worst = hi - lo; }
            printf("%s mode %d tilt %.2f aniso %2d: %d coloured pixels, worst %d\n", fn[k], mode, tilt, an, bad, worst);
        }
    }
    return 0;
}
