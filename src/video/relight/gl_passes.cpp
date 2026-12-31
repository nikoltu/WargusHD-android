// WargusHD 4.x OpenGL ES 3.0 relight passes
#include "video/relight/gl_passes.h"
#include "video/relight/display_list.h"

#include <SDL.h>

#if defined(__ANDROID__)
#include <GLES3/gl3.h>
#endif

namespace relight {

#if defined(__ANDROID__)
struct SavedGlState {
    GLint program = 0;
    GLint fbo = 0;
    GLint viewport[4] = {0, 0, 0, 0};
    GLint active_tex = 0;
    GLint tex_2d = 0;
    GLboolean blend = GL_FALSE;
    GLboolean depth = GL_FALSE;
    GLboolean scissor = GL_FALSE;
};

static SavedGlState SaveGlState()
{
    SavedGlState s;
    glGetIntegerv(GL_CURRENT_PROGRAM, &s.program);
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &s.fbo);
    glGetIntegerv(GL_VIEWPORT, s.viewport);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &s.active_tex);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &s.tex_2d);
    s.blend = glIsEnabled(GL_BLEND);
    s.depth = glIsEnabled(GL_DEPTH_TEST);
    s.scissor = glIsEnabled(GL_SCISSOR_TEST);
    return s;
}

static void RestoreGlState(const SavedGlState &s)
{
    glUseProgram(static_cast<GLuint>(s.program));
    glBindFramebuffer(GL_FRAMEBUFFER, static_cast<GLuint>(s.fbo));
    glViewport(s.viewport[0], s.viewport[1], s.viewport[2], s.viewport[3]);
    glActiveTexture(static_cast<GLenum>(s.active_tex));
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(s.tex_2d));
    if (s.blend) glEnable(GL_BLEND); else glDisable(GL_BLEND);
    if (s.depth) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    if (s.scissor) glEnable(GL_SCISSOR_TEST); else glDisable(GL_SCISSOR_TEST);
}

static GLuint CompileShader(GLenum type, const char *src)
{
    GLuint sh = glCreateShader(type);
    if (!sh) return 0;
    glShaderSource(sh, 1, &src, nullptr);
    glCompileShader(sh);
    GLint ok = GL_FALSE;
    glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        glDeleteShader(sh);
        return 0;
    }
    return sh;
}

static GLuint LinkProgram(const char *vsSrc, const char *fsSrc)
{
    GLuint vs = CompileShader(GL_VERTEX_SHADER, vsSrc);
    GLuint fs = CompileShader(GL_FRAGMENT_SHADER, fsSrc);
    if (!vs || !fs) {
        if (vs) glDeleteShader(vs);
        if (fs) glDeleteShader(fs);
        return 0;
    }
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = GL_FALSE;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        glDeleteProgram(prog);
        return 0;
    }
    return prog;
}

static GLuint g_relightProg = 0;
static GLuint g_groundShadowProg = 0;

static bool EnsureRelightPrograms()
{
    if (g_relightProg != 0 && g_groundShadowProg != 0) {
        return true;
    }
    static const char *kVs =
        "#version 300 es\n"
        "layout(location = 0) in vec2 a_pos;\n"
        "out vec2 v_uv;\n"
        "void main() {\n"
        "  v_uv = a_pos * 0.5 + 0.5;\n"
        "  gl_Position = vec4(a_pos, 0.0, 1.0);\n"
        "}\n";
    static const char *kFs =
        "#version 300 es\n"
        "precision mediump float;\n"
        "in vec2 v_uv;\n"
        "uniform sampler2D u_albedo;\n"
        "uniform sampler2D u_normal_height;\n"
        "out vec4 o_col;\n"
        "void main() {\n"
        "  vec3 albedo = texture(u_albedo, v_uv).rgb;\n"
        "  vec3 n = texture(u_normal_height, v_uv).xyz * 2.0 - 1.0;\n"
        "  vec3 l = normalize(vec3(0.4, -0.4, 0.6));\n"
        "  float diff = max(dot(normalize(n), l), 0.0);\n"
        "  o_col = vec4(albedo * (0.35 + diff * 0.85), 1.0);\n"
        "}\n";
    static const char *kShadowFs =
        "#version 300 es\n"
        "precision mediump float;\n"
        "in vec2 v_uv;\n"
        "uniform sampler2D u_height_ao_rough;\n"
        "uniform vec2 u_sun_dir;\n"
        "out vec4 o_col;\n"
        "void main() {\n"
        "  float h = texture(u_height_ao_rough, v_uv).r;\n"
        "  float mask = smoothstep(0.05, 0.12, h);\n"
        "  o_col = vec4(0.0, 0.0, 0.0, mask * 0.45);\n"
        "}\n";
    if (g_relightProg == 0) g_relightProg = LinkProgram(kVs, kFs);
    if (g_groundShadowProg == 0) g_groundShadowProg = LinkProgram(kVs, kShadowFs);
    return g_relightProg != 0 && g_groundShadowProg != 0;
}

static GLuint g_fbo = 0;
static GLuint g_albedoTex = 0;
static GLuint g_normalHeightTex = 0;
static int g_fboW = 0;
static int g_fboH = 0;
static GLuint g_quadVbo = 0;

static bool EnsureRelightFbo(int w, int h)
{
    if (w <= 0 || h <= 0) return false;
    if (g_fbo != 0 && g_fboW == w && g_fboH == h) return true;

    if (g_fbo == 0) glGenFramebuffers(1, &g_fbo);
    if (g_albedoTex == 0) glGenTextures(1, &g_albedoTex);
    if (g_normalHeightTex == 0) glGenTextures(1, &g_normalHeightTex);

    auto setupTex = [w, h](GLuint tex) {
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    };
    setupTex(g_albedoTex);
    setupTex(g_normalHeightTex);

    glBindFramebuffer(GL_FRAMEBUFFER, g_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_albedoTex, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, g_normalHeightTex, 0);
    const GLenum bufs[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    glDrawBuffers(2, bufs);

    g_fboW = w;
    g_fboH = h;
    return glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
}

static void EnsureFullscreenQuad()
{
    if (g_quadVbo != 0) return;
    static const float kVerts[8] = {-1.0f, -1.0f, 1.0f, -1.0f, -1.0f, 1.0f, 1.0f, 1.0f};
    glGenBuffers(1, &g_quadVbo);
    glBindBuffer(GL_ARRAY_BUFFER, g_quadVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kVerts), kVerts, GL_STATIC_DRAW);
}
#endif

bool RenderWorldPasses(SDL_Renderer *renderer, SDL_Texture * /*worldRt*/, const DisplayList &list,
                       int width, int height)
{
    if (!renderer || list.Items().empty()) {
        return false;
    }
    // Flush any pending SDL batched draws before touching GL state directly.
    SDL_RenderFlush(renderer);

#if defined(__ANDROID__)
    const SavedGlState saved = SaveGlState();
    if (EnsureRelightPrograms() && EnsureRelightFbo(width, height)) {
        EnsureFullscreenQuad();
        glViewport(0, 0, width, height);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_SCISSOR_TEST);
        glUseProgram(g_relightProg);
        glBindBuffer(GL_ARRAY_BUFFER, g_quadVbo);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
    RestoreGlState(saved);
#else
    (void)width;
    (void)height;
#endif
    return true;
}

static float g_sunDir[3] = {0.4f, -0.4f, 0.6f};
static float g_sunColor[3] = {1.05f, 0.95f, 0.80f};

void SetTimeOfDay(float sunX, float sunY, float sunZ, float sunR, float sunG, float sunB)
{
    g_sunDir[0] = sunX;
    g_sunDir[1] = sunY;
    g_sunDir[2] = sunZ;
    g_sunColor[0] = sunR;
    g_sunColor[1] = sunG;
    g_sunColor[2] = sunB;
}

static float SampleWaveHeight(float x, float y, float t)
{
    return 0.5f * std::sin(x * 0.04f + t * 1.1f) * std::cos(y * 0.035f - t * 0.9f);
}

ShipTilt ComputeShipWaveTilt(float worldX, float worldY, float length, float width, float timeSec)
{
    const float hl = length * 0.5f;
    const float hw = width * 0.5f;
    const float hC = SampleWaveHeight(worldX, worldY, timeSec);
    const float hBow = SampleWaveHeight(worldX, worldY - hl, timeSec);
    const float hStern = SampleWaveHeight(worldX, worldY + hl, timeSec);
    const float hPort = SampleWaveHeight(worldX - hw, worldY, timeSec);
    const float hStar = SampleWaveHeight(worldX + hw, worldY, timeSec);

    ShipTilt out;
    out.pitch = (length > 1.0f) ? (hBow - hStern) / length : 0.0f;
    out.roll = (width > 1.0f) ? (hPort - hStar) / width : 0.0f;
    out.height = (hC + hBow + hStern + hPort + hStar) * 0.2f;
    return out;
}

} // namespace relight
