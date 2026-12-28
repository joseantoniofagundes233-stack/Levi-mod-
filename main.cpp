#include <pl/Mod.hpp>
#include <pl/memory/Hook.hpp>
#include <EGL/egl.h>
#include <GLES3/gl3.h>

// false = imagem inteira (barras pretas em cima/embaixo)
// true  = preenche a tela (corta as laterais)
constexpr bool kCrop = false;

using SwapFn = EGLBoolean (*)(EGLDisplay, EGLSurface);

class VrSbs {
public:
    static VrSbs &instance() { static VrSbs m; return m; }
    bool load() { return true; }
    bool enable() {
        mHook = pl::memory::HookHandle(
            reinterpret_cast<void *>(&eglSwapBuffers),
            reinterpret_cast<void *>(&detour),
            reinterpret_cast<void **>(&sOriginal));
        return mHook.installed();
    }
    bool disable() { mHook.reset(); return true; }
    bool unload() { return true; }

private:
    pl::memory::HookHandle mHook;
    static inline SwapFn sOriginal = nullptr;

    static EGLBoolean detour(EGLDisplay d, EGLSurface s) {
        EGLint w = 0, h = 0;
        eglQuerySurface(d, s, EGL_WIDTH, &w);
        eglQuerySurface(d, s, EGL_HEIGHT, &h);
        if (w > h && h > 0) split(w, h);
        return sOriginal(d, s);
    }

    static void split(int w, int h) {
        static EGLContext ctx = EGL_NO_CONTEXT;
        static GLuint fbo = 0, tex = 0;
        static int tw = 0, th = 0;

        if (ctx != eglGetCurrentContext()) {   // contexto recriado
            ctx = eglGetCurrentContext();
            fbo = tex = 0;
            tw = th = 0;
        }

        // salva o estado do jogo
        GLint readFb, drawFb, oldTex;
        GLfloat clear[4];
        GLboolean mask[4];
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFb);
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFb);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &oldTex);
        glGetFloatv(GL_COLOR_CLEAR_VALUE, clear);
        glGetBooleanv(GL_COLOR_WRITEMASK, mask);
        GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);

        if (tw != w || th != h) {
            if (tex) glDeleteTextures(1, &tex);
            if (fbo) glDeleteFramebuffers(1, &fbo);
            glGenTextures(1, &tex);
            glBindTexture(GL_TEXTURE_2D, tex);
            glTexStorage2D(GL_TEXTURE_2D, 1, GL_RGBA8, w, h);
            glGenFramebuffers(1, &fbo);
            glBindFramebuffer(GL_FRAMEBUFFER, fbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                                   GL_TEXTURE_2D, tex, 0);
            tw = w; th = h;
        }

        glDisable(GL_SCISSOR_TEST);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);

        // 1) copia a tela do jogo
        glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo);
        glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);

        // 2) limpa e desenha duas vezes
        glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);

        const int half = w / 2;
        const int srcX = kCrop ? w / 4 : 0;
        const int srcW = kCrop ? w / 2 : w;
        const int dstH = kCrop ? h : h / 2;
        const int y = (h - dstH) / 2;
        for (int eye = 0; eye < 2; ++eye) {
            const int x = eye * half;
            glBlitFramebuffer(srcX, 0, srcX + srcW, h, x, y, x + half, y + dstH,
                              GL_COLOR_BUFFER_BIT, GL_LINEAR);
        }

        // restaura
        glBindFramebuffer(GL_READ_FRAMEBUFFER, readFb);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, drawFb);
        glBindTexture(GL_TEXTURE_2D, oldTex);
        glClearColor(clear[0], clear[1], clear[2], clear[3]);
        glColorMask(mask[0], mask[1], mask[2], mask[3]);
        if (scissor) glEnable(GL_SCISSOR_TEST);
    }
};

PL_REGISTER_MOD(VrSbs, VrSbs::instance())
