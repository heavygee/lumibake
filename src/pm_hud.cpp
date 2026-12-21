#include "pm_hud.h"
#include "hud_art.h"
#include "hud_layout.h"
#include "playlist.h"

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <GL/gl.h>
#else
#include <EGL/egl.h>
#include <GL/gl.h>
#endif
#include <ft2build.h>
#include FT_FREETYPE_H

#include <cstdlib>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <vector>

#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

using UseProgramFn = void (*)(unsigned);
static UseProgramFn pUseProgram = nullptr;

using BindVertexArrayFn = void (*)(unsigned);
static BindVertexArrayFn pBindVertexArray = nullptr;

static void *glProc(const char *name) {
#ifdef _WIN32
    void *p = reinterpret_cast<void *>(wglGetProcAddress(name));
    if (!p || p == reinterpret_cast<void *>(1) || p == reinterpret_cast<void *>(2) ||
        p == reinterpret_cast<void *>(3) || p == reinterpret_cast<void *>(-1)) {
        static HMODULE gl = LoadLibraryA("opengl32.dll");
        p = gl ? reinterpret_cast<void *>(GetProcAddress(gl, name)) : nullptr;
    }
    return p;
#else
    return reinterpret_cast<void *>(eglGetProcAddress(name));
#endif
}

static void resetFixedFunction() {
    if (!pUseProgram) {
        pUseProgram = reinterpret_cast<UseProgramFn>(glProc("glUseProgram"));
    }
    if (!pBindVertexArray) {
        pBindVertexArray = reinterpret_cast<BindVertexArrayFn>(glProc("glBindVertexArray"));
    }
    if (pUseProgram) pUseProgram(0);
    if (pBindVertexArray) pBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST);
    glColor4f(1, 1, 1, 1);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
}

static int gW = 1280;
static int gH = 720;
static FT_Library gFt = nullptr;
static FT_Face gBold = nullptr;
static FT_Face gReg = nullptr;

struct Glyph {
    GLuint tex = 0;
    int w = 0, h = 0, left = 0, top = 0, advance = 0;
};

struct FontSize {
    FT_Face face = nullptr;
    int px = 0;
    std::map<char32_t, Glyph> glyphs;
};

static FontSize gArtist, gTitle, gAlbum, gSmall, gTiny;

struct ArtTex {
    GLuint tex = 0;
    int w = 0;
    int h = 0;
};
static std::map<std::string, ArtTex> gArt;

static constexpr float kArtPx = 88.0f;
static constexpr float kArtGap = 16.0f;

static void loadFace(FT_Face *face, const char *path) {
    if (FT_New_Face(gFt, path, 0, face)) {
        throw std::runtime_error(std::string("FreeType cannot open ") + path);
    }
}

static FontSize makeSize(FT_Face face, int px) {
    FontSize fs;
    fs.face = face;
    fs.px = px;
    FT_Set_Pixel_Sizes(face, 0, px);
    return fs;
}

static Glyph &glyph(FontSize &fs, char32_t ch) {
    auto it = fs.glyphs.find(ch);
    if (it != fs.glyphs.end()) return it->second;
    FT_Set_Pixel_Sizes(fs.face, 0, fs.px);
    if (FT_Load_Char(fs.face, ch, FT_LOAD_RENDER)) {
        static Glyph empty;
        return empty;
    }
    FT_GlyphSlot g = fs.face->glyph;
    Glyph out;
    out.w = g->bitmap.width;
    out.h = g->bitmap.rows;
    out.left = g->bitmap_left;
    out.top = g->bitmap_top;
    out.advance = static_cast<int>(g->advance.x >> 6);
    glGenTextures(1, &out.tex);
    glBindTexture(GL_TEXTURE_2D, out.tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    // NVIDIA GL drops GL_ALPHA glyph textures; store coverage in alpha of RGBA.
    std::vector<unsigned char> rgba(static_cast<size_t>(out.w) * static_cast<size_t>(out.h) * 4u, 255);
    const int pitch = g->bitmap.pitch;
    for (int row = 0; row < out.h; ++row) {
        const unsigned char *src = g->bitmap.buffer + row * pitch;
        for (int col = 0; col < out.w; ++col) {
            rgba[(static_cast<size_t>(row) * out.w + col) * 4u + 3u] = src[col];
        }
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, out.w, out.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    fs.glyphs.emplace(ch, out);
    return fs.glyphs[ch];
}

static std::u32string utf8(const std::string &s) {
    std::u32string out;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        char32_t cp = c;
        size_t n = 1;
        if (c >= 0xF0) { cp = c & 0x07; n = 4; }
        else if (c >= 0xE0) { cp = c & 0x0F; n = 3; }
        else if (c >= 0xC0) { cp = c & 0x1F; n = 2; }
        for (size_t k = 1; k < n && i + k < s.size(); ++k) cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3F);
        out.push_back(cp);
        i += n;
    }
    return out;
}

static int textWidth(FontSize &fs, const std::string &text) {
    int w = 0;
    for (char32_t ch : utf8(text)) w += glyph(fs, ch).advance;
    return w;
}

static void drawText(FontSize &fs, float x, float y, const std::string &text, float r, float g, float b, float a) {
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(r, g, b, a);
    float pen = x;
    for (char32_t ch : utf8(text)) {
        Glyph &glf = glyph(fs, ch);
        if (glf.w <= 0 || glf.h <= 0 || !glf.tex) { pen += glf.advance; continue; }
        float x0 = pen + glf.left;
        float y0 = y - glf.top;
        float x1 = x0 + glf.w;
        float y1 = y0 + glf.h;
        glBindTexture(GL_TEXTURE_2D, glf.tex);
        glBegin(GL_QUADS);
        glTexCoord2f(0, 0); glVertex2f(x0, y0);
        glTexCoord2f(1, 0); glVertex2f(x1, y0);
        glTexCoord2f(1, 1); glVertex2f(x1, y1);
        glTexCoord2f(0, 1); glVertex2f(x0, y1);
        glEnd();
        pen += glf.advance;
    }
    glDisable(GL_TEXTURE_2D);
}

static void drawTextScaled(FontSize &fs, float x, float y, float scale, const std::string &text,
                           float r, float g, float b, float a) {
    if (text.empty() || a <= 0.01f || scale <= 0.01f) return;
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glTranslatef(x, y, 0);
    glScalef(scale, scale, 1);
    drawText(fs, 1.6f, 1.6f, text, 0, 0, 0, a * 0.45f);
    drawText(fs, 0, 0, text, r, g, b, a);
    glPopMatrix();
}

static int textWidthScaled(FontSize &fs, const std::string &text, float scale) {
    return static_cast<int>(std::lround(textWidth(fs, text) * scale));
}

static void rect(float x, float y, float w, float h, float r, float g, float b, float a) {
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    glVertex2f(x, y);
    glVertex2f(x + w, y);
    glVertex2f(x + w, y + h);
    glVertex2f(x, y + h);
    glEnd();
}

static std::string mmss(double sec) {
    if (sec < 0) sec = 0;
    int t = static_cast<int>(sec);
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%d:%02d", t / 60, t % 60);
    return buf;
}

static void drawRing(float cx, float cy, float rOuter, float rInner, float frac, float a) {
    const int segs = 72;
    const float start = -1.5707963f;
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    auto annulus = [&](float from, float to, float r, float g, float b, float alpha) {
        glColor4f(r, g, b, alpha);
        glBegin(GL_TRIANGLE_STRIP);
        for (int i = 0; i <= segs; ++i) {
            float t = from + (to - from) * (static_cast<float>(i) / segs);
            float c = std::cos(t);
            float s = std::sin(t);
            glVertex2f(cx + rOuter * c, cy + rOuter * s);
            glVertex2f(cx + rInner * c, cy + rInner * s);
        }
        glEnd();
    };

    annulus(0, 6.2831853f, 1, 1, 1, 0.22f * a);
    if (frac > 0.001f) {
        annulus(start, start + 6.2831853f * std::min(1.0f, frac), 0.961f, 0.843f, 0.431f, 0.95f * a);
    }
}

static ArtTex &artTexture(const std::string &path) {
    auto it = gArt.find(path);
    if (it != gArt.end()) return it->second;
    ArtTex tex;
    HudArtImage img;
    if (!path.empty() && hudDecodeArt(path.c_str(), 256, &img) && img.w > 0 && img.h > 0) {
        glGenTextures(1, &tex.tex);
        glBindTexture(GL_TEXTURE_2D, tex.tex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, img.w, img.h, 0, GL_RGBA, GL_UNSIGNED_BYTE, img.rgba.data());
        tex.w = img.w;
        tex.h = img.h;
    }
    gArt.emplace(path, tex);
    return gArt[path];
}

static bool drawArtSquare(const std::string &path, float x, float yBottom, float size, float opacity) {
    if (path.empty() || opacity <= 0.01f || size <= 1.0f) return false;
    ArtTex &art = artTexture(path);
    if (!art.tex) return false;
    const float yTop = yBottom - size;
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1, 1, 1, opacity);
    glBindTexture(GL_TEXTURE_2D, art.tex);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex2f(x, yTop);
    glTexCoord2f(1, 0); glVertex2f(x + size, yTop);
    glTexCoord2f(1, 1); glVertex2f(x + size, yBottom);
    glTexCoord2f(0, 1); glVertex2f(x, yBottom);
    glEnd();
    glDisable(GL_TEXTURE_2D);
    return true;
}

static float artSize(float scale) {
    return kArtPx * scale;
}

static float textOrigin(float x, float scale, bool hasArt) {
    return hasArt ? x + (kArtPx + kArtGap) * scale : x;
}

static void drawNowPlaying(const HudTrack &cur, float x, float scale, float opacity) {
    const float artistY = static_cast<float>(gH) - 92.0f;
    const float titleY = static_cast<float>(gH) - 56.0f;
    const float albumY = static_cast<float>(gH) - 30.0f;
    const float coverBottom = static_cast<float>(gH) - 22.0f;
    const bool hasArt = drawArtSquare(cur.art, x, coverBottom, artSize(scale), opacity);
    const float tx = textOrigin(x, scale, hasArt);
    drawTextScaled(gArtist, tx, artistY, scale, cur.artist, 0.961f, 0.843f, 0.431f, opacity);
    drawTextScaled(gTitle, tx, titleY, scale, cur.title, 1, 1, 1, opacity);
    if (!cur.album.empty()) {
        drawTextScaled(gAlbum, tx, albumY, scale, cur.album, 1, 1, 1, opacity * 0.85f);
    }
}

static const char *firstExisting(const char *envName, const char *const *candidates) {
    if (const char *fromEnv = std::getenv(envName)) {
        if (fromEnv[0]) return fromEnv;
    }
    for (int i = 0; candidates[i]; ++i) {
        std::FILE *fp = std::fopen(candidates[i], "rb");
        if (fp) {
            std::fclose(fp);
            return candidates[i];
        }
    }
    return candidates[0];
}

void hudInit(int width, int height) {
    gW = width;
    gH = height;
    if (FT_Init_FreeType(&gFt)) throw std::runtime_error("FT_Init_FreeType failed");
#ifdef _WIN32
    const char *bold[] = {"C:\\Windows\\Fonts\\arialbd.ttf", "C:\\Windows\\Fonts\\segoeuib.ttf", nullptr};
    const char *reg[] = {"C:\\Windows\\Fonts\\arial.ttf", "C:\\Windows\\Fonts\\segoeui.ttf", nullptr};
#else
    const char *bold[] = {"/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf", nullptr};
    const char *reg[] = {"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", nullptr};
#endif
    loadFace(&gBold, firstExisting("LUMIBAKE_FONT_BOLD", bold));
    loadFace(&gReg, firstExisting("LUMIBAKE_FONT_REG", reg));
    gArtist = makeSize(gBold, 28);
    gTitle = makeSize(gBold, 36);
    gAlbum = makeSize(gReg, 20);
    gSmall = makeSize(gReg, 22);
    gTiny = makeSize(gBold, 22);
}

void hudDraw(double tSec, const std::vector<HudTrack> &tracks, const std::string &vizName) {
    if (tracks.empty()) return;
    const HudLayout lay = hudLayout(tSec, tracks);
    if (lay.count <= 0) return;
    const HudTrack &cur = tracks[static_cast<size_t>(lay.idx)];

    resetFixedFunction();
    glViewport(0, 0, gW, gH);
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, gW, gH, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();
    glDisable(GL_DEPTH_TEST);

    const float barX = 48, barW = static_cast<float>(gW - 96);
    const float scrimA = 0.18f + 0.22f * lay.nowOpacity;
    rect(0, static_cast<float>(gH) - 118.0f, static_cast<float>(gW), 118.0f, 0, 0, 0, scrimA);

    if (lay.showTrackBar) {
        const float barH = lay.trackBarPx;
        const float barY = static_cast<float>(gH) - 10.0f;
        rect(barX, barY, barW, barH, 1, 1, 1, 0.22f);
        rect(barX, barY, barW * static_cast<float>(lay.trackFrac), barH, 1, 1, 1, 0.85f);
    }

    const float ringCx = static_cast<float>(gW) - 54.0f;
    const float ringCy = 52.0f;
    drawRing(ringCx, ringCy, 28.0f, 22.0f, static_cast<float>(lay.mixFrac), 1.0f);
    const int slotW = textWidth(gTiny, lay.slot);
    drawTextScaled(gTiny, ringCx - slotW * 0.5f, ringCy + 7.0f, 0.82f, lay.slot, 1, 1, 1, 0.92f);

    const std::string viz = hudVizLabel(vizName);
    if (!viz.empty()) {
        drawTextScaled(gAlbum, 48.0f, 28.0f, 0.78f, viz, 1, 1, 1, 0.78f);
    }

    const float leftX = 48.0f;
    if (lay.handoff > 0.0f && lay.idx > 0) {
        HudTrack prev;
        prev.artist = lay.prevArtist;
        prev.title = lay.prevTitle;
        prev.album = lay.prevAlbum;
        prev.art = tracks[static_cast<size_t>(lay.idx - 1)].art;
        const float u = 1.0f - lay.handoff;
        const float exitX = leftX - u * (static_cast<float>(gW) * 0.42f);
        drawNowPlaying(prev, exitX, 0.40f, 0.90f * (1.0f - u));
        const float right = static_cast<float>(gW) - 48.0f;
        const float artistY = static_cast<float>(gH) - 92.0f;
        const float titleY = static_cast<float>(gH) - 56.0f;
        const float albumY = static_cast<float>(gH) - 30.0f;
        const float coverBottom = static_cast<float>(gH) - 22.0f;
        const bool hasArt = !cur.art.empty() && artTexture(cur.art).tex;
        const float artShift = hasArt ? (kArtPx + kArtGap) : 0.0f;
        const float titleFrom = right - static_cast<float>(textWidthScaled(gTitle, cur.title, 1.0f));
        const float artistFrom = right - static_cast<float>(textWidthScaled(gArtist, cur.artist, 1.0f));
        const float blockFrom = std::min(titleFrom, artistFrom) - artShift;
        const float blockX = blockFrom + (leftX - blockFrom) * u;
        const float titleX = blockX + artShift;
        const float artistX = blockX + artShift;
        // Keep now-playing stack for the whole slide. Lerping artist from the
        // up-next album line up to artistY crosses the title baseline.
        const float incomingA = 0.90f + 0.10f * u;
        drawArtSquare(cur.art, blockX, coverBottom, kArtPx, incomingA);
        drawTextScaled(gArtist, artistX, artistY, 1.0f, cur.artist, 0.961f, 0.843f, 0.431f, incomingA);
        drawTextScaled(gTitle, titleX, titleY, 1.0f, cur.title, 1, 1, 1, incomingA);
        if (!cur.album.empty() && u > 0.55f) {
            const float albumFade = (u - 0.55f) / 0.45f;
            drawTextScaled(gAlbum, leftX + artShift, albumY, 1.0f, cur.album, 1, 1, 1, 0.85f * albumFade);
        }
        if (lay.upNextLabelOpacity > 0.01f) {
            const std::string label = "UP NEXT";
            drawTextScaled(gTiny, right - textWidthScaled(gTiny, label, 0.72f),
                           static_cast<float>(gH) - 96.0f, 0.72f, label, 0.961f, 0.843f, 0.431f, lay.upNextLabelOpacity);
        }
    } else {
        drawNowPlaying(cur, leftX, lay.nowScale, lay.nowOpacity);
        if (lay.clockOpacity > 0.01f) {
            std::string clock = mmss(lay.trackT) + " / " + mmss(lay.trackDur);
            drawTextScaled(gSmall, static_cast<float>(gW) - 48.0f - textWidthScaled(gSmall, clock, 0.85f),
                           static_cast<float>(gH) - 30.0f, 0.85f, clock, 1, 1, 1, lay.clockOpacity);
        }
        if (lay.showUpNext) {
            const float upScale = lay.upNextScale;
            const float right = static_cast<float>(gW) - 48.0f;
            const std::string label = "UP NEXT";
            drawTextScaled(gTiny, right - textWidthScaled(gTiny, label, 0.72f),
                           static_cast<float>(gH) - 96.0f, 0.72f, label, 0.961f, 0.843f, 0.431f, lay.upNextLabelOpacity);
            const std::string &nextArt = tracks[static_cast<size_t>(lay.idx + 1)].art;
            const float nextArtSize = artSize(upScale);
            const bool nextHasArt = !nextArt.empty() && artTexture(nextArt).tex;
            const float nextShift = nextHasArt ? (nextArtSize + kArtGap * upScale) : 0.0f;
            const float titleW = static_cast<float>(textWidthScaled(gTitle, lay.nextTitle, upScale));
            const float artistW = static_cast<float>(textWidthScaled(gArtist, lay.nextArtist, upScale));
            const float textRight = right;
            const float blockLeft = textRight - std::max(titleW, artistW) - nextShift;
            drawArtSquare(nextArt, blockLeft, static_cast<float>(gH) - 22.0f, nextArtSize, lay.upNextOpacity);
            drawTextScaled(gTitle, textRight - titleW, static_cast<float>(gH) - 56.0f, upScale, lay.nextTitle, 1, 1,
                           1, lay.upNextOpacity);
            drawTextScaled(gArtist, textRight - artistW, static_cast<float>(gH) - 30.0f, upScale, lay.nextArtist,
                           0.961f, 0.843f, 0.431f, lay.upNextOpacity);
        }
    }

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

void hudShutdown() {
    auto wipe = [](FontSize &fs) {
        for (auto &kv : fs.glyphs) if (kv.second.tex) glDeleteTextures(1, &kv.second.tex);
        fs.glyphs.clear();
    };
    wipe(gArtist); wipe(gTitle); wipe(gAlbum); wipe(gSmall); wipe(gTiny);
    for (auto &kv : gArt) if (kv.second.tex) glDeleteTextures(1, &kv.second.tex);
    gArt.clear();
    if (gBold) FT_Done_Face(gBold);
    if (gReg) FT_Done_Face(gReg);
    if (gFt) FT_Done_FreeType(gFt);
    gBold = gReg = nullptr;
    gFt = nullptr;
}
