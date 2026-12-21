#include "pm_hud.h"
#include "playlist.h"

#include <EGL/egl.h>
#include <GL/gl.h>
#include <ft2build.h>
#include FT_FREETYPE_H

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

static void resetFixedFunction() {
    if (!pUseProgram) {
        pUseProgram = reinterpret_cast<UseProgramFn>(eglGetProcAddress("glUseProgram"));
    }
    if (!pBindVertexArray) {
        pBindVertexArray = reinterpret_cast<BindVertexArrayFn>(eglGetProcAddress("glBindVertexArray"));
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

void hudInit(int width, int height) {
    gW = width;
    gH = height;
    if (FT_Init_FreeType(&gFt)) throw std::runtime_error("FT_Init_FreeType failed");
    loadFace(&gBold, "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf");
    loadFace(&gReg, "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf");
    gArtist = makeSize(gBold, 28);
    gTitle = makeSize(gBold, 36);
    gAlbum = makeSize(gReg, 20);
    gSmall = makeSize(gReg, 22);
    gTiny = makeSize(gBold, 22);
}

void hudDraw(double tSec, const std::vector<HudTrack> &tracks) {
    if (tracks.empty()) return;
    double mixDur = 0;
    for (const auto &t : tracks) mixDur += t.duration;
    int idx = 0;
    double acc = 0;
    for (size_t i = 0; i < tracks.size(); ++i) {
        if (tSec < acc + tracks[i].duration || i + 1 == tracks.size()) { idx = static_cast<int>(i); break; }
        acc += tracks[i].duration;
    }
    const HudTrack &cur = tracks[static_cast<size_t>(idx)];
    double trackT = std::max(0.0, tSec - acc);
    double trackFrac = cur.duration > 0 ? std::min(1.0, trackT / cur.duration) : 0;
    double mixFrac = mixDur > 0 ? std::min(1.0, tSec / mixDur) : 0;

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
    rect(0, 0, gW, 56, 0, 0, 0, 0.45f);
    rect(0, gH - 168, gW, 168, 0, 0, 0, 0.50f);
    rect(barX, 22, barW, 10, 1, 1, 1, 0.25f);
    rect(barX, 22, barW * static_cast<float>(mixFrac), 10, 0.961f, 0.843f, 0.431f, 1);
    rect(barX, gH - 36, barW, 12, 1, 1, 1, 0.25f);
    rect(barX, gH - 36, barW * static_cast<float>(trackFrac), 12, 1, 1, 1, 1);

    drawText(gSmall, barX, 50, "MIX  " + mmss(tSec) + " / " + mmss(mixDur), 1, 1, 1, 1);
    std::string slot = "TRACK " + std::to_string(idx + 1) + " / " + std::to_string(tracks.size());
    drawText(gTiny, gW - 48 - textWidth(gTiny, slot), 50, slot, 1, 1, 1, 1);
    drawText(gArtist, barX, gH - 122, cur.artist, 0.961f, 0.843f, 0.431f, 1);
    drawText(gTitle, barX, gH - 80, cur.title, 1, 1, 1, 1);
    if (!cur.album.empty()) drawText(gAlbum, barX, gH - 52, cur.album, 1, 1, 1, 0.85f);
    std::string clock = mmss(trackT) + " / " + mmss(cur.duration);
    drawText(gSmall, gW - 48 - textWidth(gSmall, clock), gH - 52, clock, 1, 1, 1, 1);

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
    if (gBold) FT_Done_Face(gBold);
    if (gReg) FT_Done_Face(gReg);
    if (gFt) FT_Done_FreeType(gFt);
    gBold = gReg = nullptr;
    gFt = nullptr;
}
