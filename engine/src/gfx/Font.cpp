// =============================================================================
// GameFont / FontLibrary — stb_truetype backed UTF-8 text rendering.
//
// Design overview
//   * FontFace        — pure CPU state: the TTF/OTF bytes, stbtt_fontinfo,
//                       metrics and advances. No renderer, no GPU, no atlas.
//   * GameFont::Impl  — FontFace + a dynamic shelf-packed RGBA8 atlas + a
//                       per-codepoint glyph cache. Glyphs rasterize on demand
//                       and are uploaded with updateTextureRegion().
//   * layout helpers  — line breaking / measuring on top of FontFace only, so
//                       measureText()/countLines() work without a Vulkan device.
//
// Atlas
//   One 2048x2048 RGBA8 page is allocated lazily on the first drawn glyph
//   (16 MiB). Every glyph is expanded from 8-bit coverage to white RGB +
//   coverage alpha and uploaded through Renderer2D::updateTextureRegion(); the
//   sprite pipeline tints it, so one atlas serves every text colour. Shelves
//   are simple top-down strips; when a page fills a second page is created
//   (kMaxAtlasPages). When that fills too the atlas is cleared and glyphs are
//   re-rasterized on demand — that is safe (no crash, no dangling UVs) but a
//   frame that happens to use more than two full pages of unique glyphs can
//   briefly show stale glyphs *within that frame*; such a frame needs roughly
//   8k+ unique glyphs and is far beyond any HUD/story screen.
//
// Filtering limitation (known, documented on purpose)
//   The public Renderer2D API exposes no sampler state, so the engine samples
//   atlas textures with its fixed linear filter. `pixelArt` therefore means
//   "rasterize without anti-aliasing" (coverage is thresholded at 50%), and
//   integer positions keep 1:1 glyphs crisp, but we cannot request
//   VK_FILTER_NEAREST, and non-unit `scale` values are filtered by the GPU.
//   For crisp scaled text load a second font with the desired pixelSize.
//
// Texture lifetime
//   Renderer2D has no texture-destroy hook in the public API, so atlas
//   textures live until the renderer is shut down. FontLibrary::clear() only
//   drops the CPU-side glyph caches; call it after the renderer is shut down.
// =============================================================================

#include "vstg/gfx/Font.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <fstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#define STB_TRUETYPE_IMPLEMENTATION
#include "stb/stb_truetype.h"

#include "vstg/core/Log.hpp"
#include "vstg/core/Utf8.hpp"

namespace vstg::gfx
{
    namespace
    {
        // ---- atlas tuning ----------------------------------------------------------
        // 2048x2048 holds ~2.5k unique CJK glyphs at 24px (glyph + 1px padding), which
        // covers a full visual-novel script's on-screen character set; a second page is
        // only materialized when that is not enough.
        constexpr int kAtlasWidth = 2048;
        constexpr int kAtlasHeight = 2048;
        constexpr int kMaxAtlasPages = 2;
        constexpr int kGlyphPadding = 1; // transparent border, avoids texture bleed
        constexpr int kTabColumns = 4; // tab stops every 4 space widths
        constexpr float kOverflowEpsilon = 0.25f; // absorbs float drift before wrapping
        constexpr float kPixelArtThreshold = 127.5f;

        [[nodiscard]] float snapToPixel(float value) noexcept { return std::floor(value + 0.5f); }

        // ---- Unicode classification (scoped to the five shipped locales + fallback) -
        [[nodiscard]] constexpr bool isTabCodepoint(std::uint32_t cp) noexcept { return cp == '\t'; }

        [[nodiscard]] constexpr bool isNewlineCodepoint(std::uint32_t cp) noexcept
        {
            return cp == '\n' || cp == '\r' || cp == 0x2028u || cp == 0x2029u;
        }

        // Breakable spaces: normal space, en/em quad family, ideographic space.
        [[nodiscard]] constexpr bool isBreakableSpace(std::uint32_t cp) noexcept
        {
            return cp == ' ' || (cp >= 0x2000u && cp <= 0x200Au) || cp == 0x202Fu || cp == 0x205Fu ||
                   cp == 0x3000u;
        }

        // No-break space: renders as a space but must not become a line break.
        [[nodiscard]] constexpr bool isNonBreakingSpace(std::uint32_t cp) noexcept { return cp == 0x00A0u; }

        // Code points that never produce a visible sprite (their glyphs are blank).
        [[nodiscard]] constexpr bool isWhitespaceCodepoint(std::uint32_t cp) noexcept
        {
            return isBreakableSpace(cp) || isNonBreakingSpace(cp) || cp == 0xFEFFu;
        }

        // Combining marks and zero-width joiners attach to the previous cluster.
        [[nodiscard]] constexpr bool isCombiningMark(std::uint32_t cp) noexcept
        {
            return (cp >= 0x0300u && cp <= 0x036Fu) || (cp >= 0x0483u && cp <= 0x0489u) ||
                   (cp >= 0x0591u && cp <= 0x05BDu) || (cp >= 0x0610u && cp <= 0x061Au) ||
                   (cp >= 0x064Bu && cp <= 0x065Fu) || (cp >= 0x0670u && cp <= 0x0670u) ||
                   (cp >= 0x06D6u && cp <= 0x06EDu) || (cp >= 0x0E31u && cp <= 0x0E3Au) ||
                   (cp >= 0x0E47u && cp <= 0x0E4Eu) || (cp >= 0x0EB1u && cp <= 0x0EBCu) ||
                   (cp >= 0x1AB0u && cp <= 0x1AFFu) || (cp >= 0x1DC0u && cp <= 0x1DFFu) ||
                   (cp >= 0x20D0u && cp <= 0x20FFu) || (cp >= 0xFE20u && cp <= 0xFE2Fu) ||
                   (cp >= 0xFE00u && cp <= 0xFE0Fu) || cp == 0x200Du /* ZWJ */;
        }

        // CJK ideographs, kana, hangul and CJK punctuation: these break anywhere.
        [[nodiscard]] constexpr bool isCjkCodepoint(std::uint32_t cp) noexcept
        {
            return (cp >= 0x2E80u && cp <= 0x2EFFu) || // CJK radicals supplement
                   (cp >= 0x3000u && cp <= 0x303Fu) || // CJK symbols and punctuation
                   (cp >= 0x3040u && cp <= 0x309Fu) || // hiragana
                   (cp >= 0x30A0u && cp <= 0x30FFu) || // katakana
                   (cp >= 0x3100u && cp <= 0x312Fu) || // bopomofo
                   (cp >= 0x3130u && cp <= 0x318Fu) || // hangul compatibility jamo
                   (cp >= 0x31F0u && cp <= 0x31FFu) || // katakana phonetic extensions
                   (cp >= 0x3400u && cp <= 0x4DBFu) || // CJK extension A
                   (cp >= 0x4E00u && cp <= 0x9FFFu) || // CJK unified ideographs
                   (cp >= 0xA000u && cp <= 0xA4CFu) || // yi
                   (cp >= 0xAC00u && cp <= 0xD7AFu) || // hangul syllables
                   (cp >= 0xF900u && cp <= 0xFAFFu) || // CJK compatibility ideographs
                   (cp >= 0xFE30u && cp <= 0xFE4Fu) || // CJK compatibility forms
                   (cp >= 0xFF00u && cp <= 0xFF65u) || // halfwidth/fullwidth forms
                   (cp >= 0x1F200u && cp <= 0x1F2FFu) || // enclosed ideographic supplement
                   (cp >= 0x20000u && cp <= 0x2FA1Fu); // CJK extension B+
        }

        // Kinsoku shori (line-break prohibition) for Japanese/Chinese typesetting.
        // Characters that may not start a line: closing punctuation and brackets,
        // small kana, iteration/prolongation marks and a few unit symbols.
        [[nodiscard]] constexpr bool mustNotStartLine(std::uint32_t cp) noexcept
        {
            switch (cp)
            {
                // ASCII closing punctuation
                case U',':
                case U'.':
                case U'!':
                case U'?':
                case U':':
                case U';':
                case U')':
                case U']':
                case U'}':
                case U'/':
                // CJK closers and CJK punctuation (、。〃〻・ and the 〈…〛 closing set)
                case U'\u3001':
                case U'\u3002':
                case U'\u3003':
                case U'\u303B':
                case U'\u30FB':
                case U'\u3009':
                case U'\u300B':
                case U'\u300D':
                case U'\u300F':
                case U'\u3011':
                case U'\u3015':
                case U'\u3017':
                case U'\u3019':
                case U'\u301B':
                // fullwidth closing punctuation
                case U'\uFF01':
                case U'\uFF05':
                case U'\uFF09':
                case U'\uFF0C':
                case U'\uFF0E':
                case U'\uFF1A':
                case U'\uFF1B':
                case U'\uFF1E':
                case U'\uFF1F':
                case U'\uFF3D':
                case U'\uFF5D':
                case U'\uFF5E':
                case U'\uFF60':
                case U'\uFF63':
                case U'\uFF64':
                case U'\uFF65':
                // prolongation / iteration marks
                case U'\u3005':
                case U'\u301C':
                case U'\u30FC':
                case U'\u309D':
                case U'\u309E':
                case U'\u30FD':
                case U'\u30FE':
                // small kana that may not start a line
                case U'\u3041':
                case U'\u3043':
                case U'\u3045':
                case U'\u3047':
                case U'\u3049':
                case U'\u3063':
                case U'\u3083':
                case U'\u3085':
                case U'\u3087':
                case U'\u308E':
                case U'\u30A1':
                case U'\u30A3':
                case U'\u30A5':
                case U'\u30A7':
                case U'\u30A9':
                case U'\u30C3':
                case U'\u30E3':
                case U'\u30E5':
                case U'\u30E7':
                case U'\u30EE':
                case U'\u30F5':
                case U'\u30F6':
                // unit symbols that must stay with the preceding number
                case U'\u2103':
                case U'\u00B0':
                    return true;
                default:
                    return false;
            }
        }

        // Characters that may not end a line (opening punctuation).
        [[nodiscard]] constexpr bool mustNotEndLine(std::uint32_t cp) noexcept
        {
            switch (cp)
            {
                case U'(':
                case U'[':
                case U'{':
                case U'\uFF08':
                case U'\uFF3B':
                case U'\uFF5B':
                case U'\u300C':
                case U'\u300E':
                case U'\u3010':
                case U'\u3008':
                case U'\u300A':
                case U'\u3014':
                case U'\u3016':
                case U'\u3018':
                case U'\u301A':
                case U'\uFF62':
                    return true;
                default:
                    return false;
            }
        }

        // May a line start with `cp`? Used for the kinsoku fallback in the wrapper.
        [[nodiscard]] constexpr bool canStartLine(std::uint32_t cp) noexcept { return !mustNotStartLine(cp); }

        // True when a line break may be inserted between two adjacent clusters.
        [[nodiscard]] constexpr bool canBreakBetween(const std::uint32_t previous,
                                                     const std::uint32_t next) noexcept
        {
            if (previous == '\t') { return true; }
            if (next == ' ' || next == '\t')
            {
                return false; // break after the space run, not before it
            }
            if (previous == ' ') { return true; }
            if (isCjkCodepoint(previous) || isCjkCodepoint(next))
            {
                return !mustNotStartLine(next) && !mustNotEndLine(previous);
            }
            // Latin words only break at spaces, after a hyphen or after a slash.
            return previous == '-' || previous == 0x2010u || previous == 0x2013u || previous == '/';
        }

        [[nodiscard]] float tabStopAdvance(float pen, float tabWidth) noexcept
        {
            if (!(tabWidth > 0.0f)) { return 0.0f; }
            float advance = tabWidth - std::fmod(pen, tabWidth);
            if (!(advance > 0.0f)) { advance = tabWidth; }
            return advance;
        }

        // ===========================================================================
        // FontFace — CPU-only font state
        // ===========================================================================

        struct FontFace
        {
            std::vector<std::uint8_t> bytes{};
            stbtt_fontinfo info{};
            bool loaded{false};

            int pixelSize{24};
            bool pixelArt{false};
            bool hinting{true};

            float scale{1.0f}; // stbtt scale: pixelSize / (ascent - descent)
            float ascentPx{0.0f}; // distance above the baseline (positive)
            float descentPx{0.0f}; // distance below the baseline (positive)
            float lineGapPx{0.0f}; // extra space between lines
            float lineHeightPx{0.0f};

            // Reads the file and initializes stbtt. On failure returns false and fills
            // `error` with a user-facing message (the caller caches it in lastError()).
            [[nodiscard]] bool load(const std::filesystem::path &file, const FontRequest &request,
                                    std::string *error);

            [[nodiscard]] int glyphIndex(std::uint32_t codepoint) const
            {
                return stbtt_FindGlyphIndex(&info, static_cast<int>(codepoint));
            }

            [[nodiscard]] bool hasGlyph(std::uint32_t codepoint) const { return glyphIndex(codepoint) != 0; }

            // Advance in base pixels (hint-snapped to whole pixels when hinting is on).
            [[nodiscard]] float advancePx(std::uint32_t codepoint) const
            {
                int advanceUnits = 0;
                int leftSideBearing = 0;
                stbtt_GetCodepointHMetrics(&info, static_cast<int>(codepoint), &advanceUnits,
                                           &leftSideBearing);
                return scaleUnits(advanceUnits);
            }

            [[nodiscard]] float advancePxFromUnits(int advanceUnits) const { return scaleUnits(advanceUnits); }

            // Kerning adjustment between two code points in base pixels.
            [[nodiscard]] float kernPx(std::uint32_t previous, std::uint32_t next) const
            {
                if (previous == 0 || next == 0) { return 0.0f; }
                const int kernUnits =
                        stbtt_GetCodepointKernAdvance(&info, static_cast<int>(previous), static_cast<int>(next));
                if (kernUnits == 0) { return 0.0f; }
                return scaleUnits(kernUnits);
            }

            [[nodiscard]] float scaleUnits(int units) const noexcept
            {
                const float pixels = static_cast<float>(units) * scale;
                return hinting ? std::round(pixels) : pixels;
            }

            // Width in pixels of one tab stop (4 space advances, clamped to something
            // visible for fonts without a usable space glyph).
            [[nodiscard]] float tabWidth(float drawScale) const noexcept
            {
                float spaceAdvance = advancePx(' ') * drawScale;
                if (!(spaceAdvance > 0.0f))
                {
                    spaceAdvance = std::max(1.0f, static_cast<float>(pixelSize) * 0.25f * drawScale);
                }
                return spaceAdvance * static_cast<float>(kTabColumns);
            }
        };

        bool FontFace::load(const std::filesystem::path &file, const FontRequest &request,
                            std::string *error)
        {
            auto fail = [error](std::string message)
            {
                if (error != nullptr) { *error = std::move(message); }
                return false;
            };

            pixelSize = request.pixelSize;
            pixelArt = request.pixelArt;
            hinting = request.hinting;

            std::ifstream stream(file, std::ios::binary | std::ios::ate);
            if (!stream) { return fail("cannot open font file: " + file.string()); }
            const std::streamoff fileSize = stream.tellg();
            if (fileSize <= 0) { return fail("font file is empty: " + file.string()); }
            constexpr std::streamoff kMaxFontBytes = 64 * 1024 * 1024;
            if (fileSize > kMaxFontBytes) { return fail("font file is too large (max 64 MiB): " + file.string()); }
            bytes.resize(static_cast<std::size_t>(fileSize));
            stream.seekg(0, std::ios::beg);
            stream.read(reinterpret_cast<char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
            if (!stream)
            {
                bytes.clear();
                return fail("failed to read font file: " + file.string());
            }

            // TTC collections: face 0 is the first font. Plain TTF/OTF returns offset 0.
            const int offset = stbtt_GetFontOffsetForIndex(bytes.data(), 0);
            if (offset < 0 || stbtt_InitFont(&info, bytes.data(), offset) == 0)
            {
                bytes.clear();
                return fail("not a valid TrueType/OpenType font: " + file.string());
            }

            int ascentUnits = 0;
            int descentUnits = 0;
            int lineGapUnits = 0;
            stbtt_GetFontVMetrics(&info, &ascentUnits, &descentUnits, &lineGapUnits);
            if (ascentUnits - descentUnits <= 0)
            {
                bytes.clear();
                return fail("font has invalid vertical metrics: " + file.string());
            }

            // `pixelSize` is the rasterized ascender-to-descender height in logical
            // pixels (stb_truetype's definition of a "pixel height"), so a sprite font
            // designed at 8 px renders 1:1 when requested with pixelSize = 8.
            scale = stbtt_ScaleForPixelHeight(&info, static_cast<float>(pixelSize));
            const float rawAscent = static_cast<float>(ascentUnits) * scale;
            const float rawDescent = -static_cast<float>(descentUnits) * scale;
            const float rawLineGap = std::max(0.0f, static_cast<float>(lineGapUnits) * scale);
            if (hinting)
            {
                ascentPx = std::round(rawAscent);
                descentPx = std::round(rawDescent);
                lineGapPx = std::round(rawLineGap);
            } else
            {
                ascentPx = rawAscent;
                descentPx = rawDescent;
                lineGapPx = rawLineGap;
            }
            lineHeightPx = ascentPx + descentPx + lineGapPx;
            loaded = true;
            return true;
        }

        // ===========================================================================
        // Layout — cluster tokenization + greedy wrapping (no GPU, no atlas)
        // ===========================================================================

        enum class ClusterKind : std::uint8_t { Glyph, Space, Tab, Newline };

        struct Cluster
        {
            std::size_t beginByte{0}; // first byte of the cluster
            std::size_t endByte{0}; // one past the last byte
            std::uint32_t codepoint{0}; // first code point (base character)
            float advance{0.0f}; // visible advance in draw pixels (no kerning)
            float kern{0.0f}; // kerning with the previous cluster, draw pixels
            ClusterKind kind{ClusterKind::Glyph};
        };

        struct Line
        {
            std::size_t beginByte{0};
            std::size_t endByte{0};
            float width{0.0f};
        };

        [[nodiscard]] std::vector<Cluster> buildClusters(const FontFace &face, std::string_view text,
                                                         float scale)
        {
            std::vector<Cluster> clusters;
            clusters.reserve(text.size() / 2u + 1u);
            std::uint32_t previousCodepoint = 0;
            std::size_t offset = 0;
            while (offset < text.size())
            {
                const core::Utf8Codepoint decoded = core::decode(text, offset);
                if (decoded.length == 0) { break; }
                if (!decoded.valid)
                {
                    offset += decoded.length; // malformed byte: skip it during layout
                    continue;
                }
                const std::uint32_t codepoint = decoded.codepoint;
                const std::size_t codepointEnd = offset + decoded.length;

                if (codepoint == '\r')
                {
                    offset = codepointEnd;
                    continue;
                }
                if (isNewlineCodepoint(codepoint))
                {
                    Cluster cluster;
                    cluster.beginByte = offset;
                    cluster.endByte = codepointEnd;
                    cluster.codepoint = codepoint;
                    cluster.kind = ClusterKind::Newline;
                    clusters.push_back(cluster);
                    previousCodepoint = 0;
                    offset = codepointEnd;
                    continue;
                }
                // Combining marks and joiner sequences stay attached to their base
                // cluster so a wrap can never split a grapheme-like sequence apart.
                if (isCombiningMark(codepoint) && !clusters.empty() &&
                    clusters.back().kind == ClusterKind::Glyph && clusters.back().endByte == offset)
                {
                    clusters.back().endByte = codepointEnd;
                    clusters.back().advance += face.advancePx(codepoint) * scale;
                    offset = codepointEnd;
                    continue;
                }

                Cluster cluster;
                cluster.beginByte = offset;
                cluster.endByte = codepointEnd;
                cluster.codepoint = codepoint;
                cluster.advance = face.advancePx(codepoint) * scale;
                if (previousCodepoint != 0) { cluster.kern = face.kernPx(previousCodepoint, codepoint) * scale; }
                if (codepoint == '\t') { cluster.kind = ClusterKind::Tab; } else if (isBreakableSpace(codepoint))
                {
                    cluster.kind = ClusterKind::Space;
                }
                clusters.push_back(cluster);
                previousCodepoint = codepoint == '\t' ? 0 : codepoint;
                offset = codepointEnd;
            }
            return clusters;
        }

        // Greedy wrapper shared by measureText/countLines/drawWrappedText.
        //
        // `maxWidth <= 0` disables automatic wrapping (explicit newlines still split).
        // Lines are trimmed of trailing spaces for measurement and drawing; leading
        // spaces of continuation lines created by an automatic wrap are dropped, while
        // explicit newlines keep their indentation.
        [[nodiscard]] std::vector<Line> layoutLines(const FontFace &face, std::string_view text,
                                                    float scale, float maxWidth)
        {
            std::vector<Line> lines;
            const std::vector<Cluster> clusters = buildClusters(face, text, scale);
            if (clusters.empty()) { return lines; }
            const bool wrap = maxWidth > 0.0f;
            const std::size_t noBreak = static_cast<std::size_t>(-1);
            std::size_t lineStart = 0;
            std::size_t breakPos = noBreak; // first cluster of the continuation line
            float pen = 0.0f;
            std::size_t index = 0;

            auto appendLine = [&](std::size_t begin, std::size_t end)
            {
                std::size_t trimmed = end;
                while (trimmed > begin && (clusters[trimmed - 1].kind == ClusterKind::Space ||
                                           clusters[trimmed - 1].kind == ClusterKind::Tab)) { --trimmed; }
                float linePen = 0.0f;
                for (std::size_t k = begin; k < trimmed; ++k)
                {
                    if (k > begin) { linePen += clusters[k].kern; }
                    if (clusters[k].kind == ClusterKind::Tab)
                    {
                        linePen += tabStopAdvance(linePen, face.tabWidth(scale));
                    } else { linePen += clusters[k].advance; }
                }
                Line line;
                line.beginByte = begin < clusters.size() ? clusters[begin].beginByte : text.size();
                line.endByte = trimmed < clusters.size() ? clusters[trimmed].beginByte : text.size();
                line.width = linePen;
                lines.push_back(line);
            };

            while (index < clusters.size())
            {
                const Cluster &current = clusters[index];
                if (current.kind == ClusterKind::Newline)
                {
                    appendLine(lineStart, index);
                    ++index;
                    lineStart = index;
                    pen = 0.0f;
                    breakPos = noBreak;
                    continue;
                }

                const float advance = current.kind == ClusterKind::Tab
                                          ? tabStopAdvance(pen, face.tabWidth(scale))
                                          : current.advance;
                const float kern = index > lineStart ? current.kern : 0.0f;
                const float needed = kern + advance;

                if (wrap && index > lineStart && pen + needed > maxWidth + kOverflowEpsilon)
                {
                    if (breakPos != noBreak)
                    {
                        appendLine(lineStart, breakPos);
                        lineStart = breakPos;
                        while (lineStart < clusters.size() &&
                               (clusters[lineStart].kind == ClusterKind::Space ||
                                clusters[lineStart].kind == ClusterKind::Tab))
                        {
                            ++lineStart; // drop the spaces that caused the break
                        }
                        index = lineStart;
                        pen = 0.0f;
                        breakPos = noBreak;
                        continue;
                    }
                    // No legal break point inside the line: a single unbreakable token
                    // is wider than maxWidth. Kinsoku fallback: if the overflowing
                    // character may not start a line, move the previous cluster down so
                    // the punctuation stays attached to it.
                    if (!canStartLine(clusters[index].codepoint) && index > lineStart + 1)
                    {
                        appendLine(lineStart, index - 1);
                        lineStart = index - 1;
                        index = lineStart;
                        pen = 0.0f;
                        breakPos = noBreak;
                        continue;
                    }
                    if (index > lineStart)
                    {
                        // hard break inside the oversized token
                        appendLine(lineStart, index);
                        lineStart = index;
                        while (lineStart < clusters.size() &&
                               (clusters[lineStart].kind == ClusterKind::Space ||
                                clusters[lineStart].kind == ClusterKind::Tab))
                        {
                            ++lineStart; // never start a line with the spaces we broke on
                        }
                        index = lineStart;
                        pen = 0.0f;
                        breakPos = noBreak;
                        continue;
                    }
                }

                pen += needed;
                ++index;
                if (index < clusters.size() && clusters[index].kind != ClusterKind::Newline)
                {
                    const bool breakable =
                            current.kind == ClusterKind::Space || current.kind == ClusterKind::Tab ||
                            canBreakBetween(current.codepoint, clusters[index].codepoint);
                    if (breakable) { breakPos = index; }
                }
            }
            if (lineStart < clusters.size()) { appendLine(lineStart, clusters.size()); }
            return lines;
        }
    } // namespace

    // ===========================================================================
    // GameFont::Impl
    // ===========================================================================

    struct GameFont::Impl
    {
        struct Glyph
        {
            TextureHandle texture{kInvalidTexture};
            Rect source{}; // atlas texel rect (interior of the padded region)
            float advance{0.0f}; // base pixels
            int bitmapWidth{0};
            int bitmapHeight{0};
            int xoffset{0}; // bitmap box origin relative to the pen (stbtt, +y down)
            int yoffset{0};
            bool inAtlas{false}; // true when a sprite can be drawn
            bool drawBox{false}; // true when this is a missing glyph with no .notdef
        };

        struct AtlasPage
        {
            TextureHandle texture{kInvalidTexture};
            int penX{0};
            int shelfY{0};
            int shelfHeight{0};
            bool exhausted{false};
        };

        // One rasterized glyph waiting for its atlas shelf to be uploaded.
        // Renderer2D::updateTextureRegion() costs a queue submit + vkQueueWaitIdle
        // per call, so uploading glyph-by-glyph would stall the first frame of a
        // CJK story line (hundreds of glyphs). Glyphs are therefore queued here and
        // flushed as one updateTextureRegion() per atlas shelf: a whole paragraph
        // typically needs 1-3 uploads instead of one per character.
        struct PendingGlyph
        {
            int pageIndex{0};
            int x{0};
            int y{0};
            int width{0};
            int height{0};
            int shelfY{0};
            int shelfHeight{0};
            std::vector<std::uint8_t> pixels{};
        };

        Renderer2D *renderer{nullptr};
        FontFace face{};
        std::filesystem::path path{};
        std::string textureName{};
        std::string error{};
        bool valid{false};

        std::vector<AtlasPage> pages{};
        std::unordered_map<std::uint32_t, Glyph> glyphs{};
        Glyph notdefGlyph{};
        bool notdefReady{false};
        bool atlasUnavailable{false};
        TextureHandle fallbackTexture{kInvalidTexture};
        std::vector<PendingGlyph> pendingGlyphs{};

        [[nodiscard]] bool initialize(const FontRequest &request, const std::filesystem::path &file,
                                      std::string *errorMessage);

        void drawString(Renderer2D &renderer, std::string_view text, float originX, float baselineY,
                        Color color, float scale);

        [[nodiscard]] const Glyph *glyphFor(std::uint32_t codepoint);

        void ensureNotdefGlyph();

        [[nodiscard]] bool rasterizeGlyph(int glyphIndex, int x0, int y0, int x1, int y1, Glyph &glyph);

        [[nodiscard]] bool flushPendingUploads();

        [[nodiscard]] bool createAtlasPage();

        [[nodiscard]] bool allocateFromPage(int pageIndex, int width, int height, int &x, int &y);

        [[nodiscard]] bool ensureAtlasRegion(int width, int height, int &pageIndex, int &x, int &y);

        void resetAtlas();

        [[nodiscard]] TextureHandle fallbackTextureForBoxes();

        void drawFallbackBox(Renderer2D &renderer, const Rect &box, Color color);
    };

    bool GameFont::Impl::initialize(const FontRequest &request, const std::filesystem::path &file,
                                    std::string *errorMessage)
    {
        path = file;
        if (!face.load(file, request, errorMessage)) { return false; }
        // Texture name: "<stem>@<px>". The renderer keeps it for debugging/CI.
        std::string stem = file.stem().string();
        if (stem.empty()) { stem = "font"; }
        textureName = stem + "@" + std::to_string(request.pixelSize) + "px";
        valid = true;
        return true;
    }

    // ---- atlas ----------------------------------------------------------------

    bool GameFont::Impl::createAtlasPage()
    {
        if (renderer == nullptr)
        {
            error = "font atlas requires a renderer";
            atlasUnavailable = true;
            return false;
        }
        std::vector<std::uint8_t> pixels(static_cast<std::size_t>(kAtlasWidth) *
                                         static_cast<std::size_t>(kAtlasHeight) * 4u,
                                         0u);
        AtlasPage page;
        const std::string name = textureName + "#" + std::to_string(pages.size());
        page.texture = renderer->createTextureFromMemory(name, pixels.data(), kAtlasWidth, kAtlasHeight);
        if (page.texture == kInvalidTexture)
        {
            error = "renderer could not create font atlas texture";
            atlasUnavailable = true;
            VSTG_LOG_ERROR("vstg::gfx::GameFont: %s", error.c_str());
            return false;
        }
        pages.push_back(page);
        return true;
    }

    bool GameFont::Impl::allocateFromPage(int pageIndex, int width, int height, int &x, int &y)
    {
        if (pageIndex < 0 || pageIndex >= static_cast<int>(pages.size())) { return false; }
        AtlasPage &page = pages[static_cast<std::size_t>(pageIndex)];
        if (page.exhausted) { return false; }
        if (page.shelfHeight <= 0)
        {
            // Fresh page: first shelf starts at the top.
            page.shelfY = 0;
            page.shelfHeight = height;
            page.penX = width;
            x = 0;
            y = 0;
            return true;
        }
        // Only reuse the current shelf when the glyph fits vertically too: mixing
        // taller glyphs (CJK) into a shelf sized for Latin glyphs would overlap the
        // next shelf.
        if (height <= page.shelfHeight && page.penX + width <= kAtlasWidth)
        {
            x = page.penX;
            y = page.shelfY;
            page.penX += width;
            return true;
        }
        const int nextShelfY = page.shelfY + page.shelfHeight;
        if (nextShelfY + height <= kAtlasHeight)
        {
            page.shelfY = nextShelfY;
            page.shelfHeight = height;
            page.penX = width;
            x = 0;
            y = nextShelfY;
            return true;
        }
        page.exhausted = true;
        return false;
    }

    bool GameFont::Impl::ensureAtlasRegion(int width, int height, int &pageIndex, int &x, int &y)
    {
        for (int page = 0; page < static_cast<int>(pages.size()); ++page)
        {
            if (allocateFromPage(page, width, height, x, y))
            {
                pageIndex = page;
                return true;
            }
        }
        if (static_cast<int>(pages.size()) < kMaxAtlasPages)
        {
            if (!createAtlasPage()) { return false; }
            const int page = static_cast<int>(pages.size()) - 1;
            if (allocateFromPage(page, width, height, x, y))
            {
                pageIndex = page;
                return true;
            }
        }
        return false;
    }

    void GameFont::Impl::resetAtlas()
    {
        for (AtlasPage &page: pages)
        {
            page.penX = 0;
            page.shelfY = 0;
            page.shelfHeight = 0;
            page.exhausted = false;
        }
        glyphs.clear();
        pendingGlyphs.clear(); // their shelf positions are being reused
        notdefGlyph = Glyph{};
        notdefReady = false;
        VSTG_LOG_WARN("vstg::gfx::GameFont: atlas exhausted, clearing glyph cache (%d page(s))",
                      static_cast<int>(pages.size()));
    }

    // ---- glyph rasterization --------------------------------------------------

    bool GameFont::Impl::rasterizeGlyph(int glyphIndex, int x0, int y0, int x1, int y1, Glyph &glyph)
    {
        const int width = x1 - x0;
        const int height = y1 - y0;
        if (width <= 0 || height <= 0)
        {
            // Blank glyph (e.g. the space character): advance only.
            glyph.inAtlas = false;
            glyph.drawBox = false;
            return true;
        }
        const int paddedWidth = width + 2 * kGlyphPadding;
        const int paddedHeight = height + 2 * kGlyphPadding;
        if (paddedWidth > kAtlasWidth || paddedHeight > kAtlasHeight)
        {
            // A single glyph larger than the whole page: cannot ever store it.
            glyph.inAtlas = false;
            glyph.drawBox = true;
            return false;
        }

        int pageIndex = -1;
        int x = 0;
        int y = 0;
        if (!ensureAtlasRegion(paddedWidth, paddedHeight, pageIndex, x, y))
        {
            resetAtlas();
            if (!ensureAtlasRegion(paddedWidth, paddedHeight, pageIndex, x, y))
            {
                glyph.inAtlas = false;
                glyph.drawBox = true;
                return false;
            }
        }
        const AtlasPage &page = pages[static_cast<std::size_t>(pageIndex)];

        std::vector<std::uint8_t> coverage(static_cast<std::size_t>(width) *
                                           static_cast<std::size_t>(height));
        stbtt_MakeGlyphBitmap(&face.info, coverage.data(), width, height, width, face.scale,
                              face.scale, glyphIndex);

        // Expand 8-bit coverage to white RGB + alpha so the sprite pipeline can tint
        // the glyph with any Color. The kGlyphPadding border stays transparent so
        // the GPU's linear filter cannot sample a neighbouring glyph. The glyph is
        // queued for the next shelf-strip upload (see flushPendingUploads()).
        PendingGlyph pending;
        pending.pageIndex = pageIndex;
        pending.x = x;
        pending.y = y;
        pending.width = paddedWidth;
        pending.height = paddedHeight;
        pending.shelfY = page.shelfY;
        pending.shelfHeight = page.shelfHeight;
        pending.pixels.assign(static_cast<std::size_t>(paddedWidth) *
                              static_cast<std::size_t>(paddedHeight) * 4u,
                              0u);
        for (int row = 0; row < height; ++row)
        {
            for (int column = 0; column < width; ++column)
            {
                std::uint8_t alpha = coverage[static_cast<std::size_t>(row) *
                                              static_cast<std::size_t>(width) +
                                              static_cast<std::size_t>(column)];
                if (face.pixelArt) { alpha = static_cast<float>(alpha) >= kPixelArtThreshold ? 255u : 0u; }
                const std::size_t destination =
                        ((static_cast<std::size_t>(row) + kGlyphPadding) *
                         static_cast<std::size_t>(paddedWidth) +
                         static_cast<std::size_t>(column) + kGlyphPadding) *
                        4u;
                pending.pixels[destination + 0] = 255u;
                pending.pixels[destination + 1] = 255u;
                pending.pixels[destination + 2] = 255u;
                pending.pixels[destination + 3] = alpha;
            }
        }
        pendingGlyphs.push_back(std::move(pending));

        glyph.texture = page.texture;
        glyph.source = Rect{
            static_cast<float>(x + kGlyphPadding),
            static_cast<float>(y + kGlyphPadding), static_cast<float>(width),
            static_cast<float>(height)
        };
        glyph.bitmapWidth = width;
        glyph.bitmapHeight = height;
        glyph.xoffset = x0;
        glyph.yoffset = y0;
        glyph.inAtlas = true;
        glyph.drawBox = false;
        return true;
    }

    bool GameFont::Impl::flushPendingUploads()
    {
        if (pendingGlyphs.empty() || atlasUnavailable)
        {
            pendingGlyphs.clear();
            return !atlasUnavailable;
        }
        if (renderer == nullptr)
        {
            pendingGlyphs.clear();
            return false;
        }

        // Order by page/shelf/x so every (page, shelf) group is contiguous. Glyphs
        // are appended to a shelf monotonically, so firstX..lastX of a group is
        // freshly allocated space and can never cover an already uploaded glyph.
        std::sort(pendingGlyphs.begin(), pendingGlyphs.end(),
                  [](const PendingGlyph &a, const PendingGlyph &b)
                  {
                      if (a.pageIndex != b.pageIndex) return a.pageIndex < b.pageIndex;
                      if (a.shelfY != b.shelfY) return a.shelfY < b.shelfY;
                      return a.x < b.x;
                  });

        bool ok = true;
        std::size_t index = 0;
        std::vector<std::uint8_t> strip;
        while (index < pendingGlyphs.size() && ok)
        {
            const int pageIndex = pendingGlyphs[index].pageIndex;
            const int shelfY = pendingGlyphs[index].shelfY;
            int firstX = pendingGlyphs[index].x;
            int lastX = pendingGlyphs[index].x + pendingGlyphs[index].width;
            int shelfHeight = pendingGlyphs[index].shelfHeight;
            std::size_t end = index;
            while (end < pendingGlyphs.size() && pendingGlyphs[end].pageIndex == pageIndex &&
                   pendingGlyphs[end].shelfY == shelfY)
            {
                firstX = std::min(firstX, pendingGlyphs[end].x);
                lastX = std::max(lastX, pendingGlyphs[end].x + pendingGlyphs[end].width);
                shelfHeight = std::max(shelfHeight, pendingGlyphs[end].shelfHeight);
                ++end;
            }
            const int stripWidth = lastX - firstX;
            strip.assign(static_cast<std::size_t>(stripWidth) * static_cast<std::size_t>(shelfHeight) * 4u,
                         0u);
            for (std::size_t glyphIndex = index; glyphIndex < end; ++glyphIndex)
            {
                const PendingGlyph &glyph = pendingGlyphs[glyphIndex];
                const int destinationX = glyph.x - firstX;
                const int destinationY = glyph.y - shelfY;
                for (int row = 0; row < glyph.height; ++row)
                {
                    std::uint8_t *destination =
                            strip.data() +
                            (static_cast<std::size_t>(destinationY + row) *
                             static_cast<std::size_t>(stripWidth) +
                             static_cast<std::size_t>(destinationX)) *
                            4u;
                    std::copy(glyph.pixels.data() + static_cast<std::size_t>(row) *
                              static_cast<std::size_t>(glyph.width) * 4u,
                              glyph.pixels.data() +
                              static_cast<std::size_t>(row + 1) *
                              static_cast<std::size_t>(glyph.width) * 4u,
                              destination);
                }
            }
            const AtlasPage &page = pages[static_cast<std::size_t>(pageIndex)];
            if (!renderer->updateTextureRegion(page.texture, firstX, shelfY, stripWidth, shelfHeight,
                                               strip.data()))
            {
                error = "renderer rejected a font atlas upload";
                atlasUnavailable = true;
                VSTG_LOG_ERROR("vstg::gfx::GameFont: %s", error.c_str());
                ok = false;
            }
            index = end;
        }
        pendingGlyphs.clear();
        return ok;
    }

    void GameFont::Impl::ensureNotdefGlyph()
    {
        if (notdefReady) { return; }
        notdefReady = true; // set first: resetAtlas() may re-enter during rasterization
        Glyph glyph;
        int advanceUnits = 0;
        int leftSideBearing = 0;
        stbtt_GetGlyphHMetrics(&face.info, 0, &advanceUnits, &leftSideBearing);
        glyph.advance = face.advancePxFromUnits(advanceUnits);

        if (stbtt_IsGlyphEmpty(&face.info, 0) != 0)
        {
            glyph.drawBox = true; // no .notdef outline: draw a hollow placeholder box
            notdefGlyph = glyph;
            return;
        }
        int x0 = 0;
        int y0 = 0;
        int x1 = 0;
        int y1 = 0;
        stbtt_GetGlyphBitmapBox(&face.info, 0, face.scale, face.scale, &x0, &y0, &x1, &y1);
        if (!rasterizeGlyph(0, x0, y0, x1, y1, glyph))
        {
            glyph.inAtlas = false;
            glyph.drawBox = true;
        }
        notdefGlyph = glyph;
        notdefReady = true;
    }

    const GameFont::Impl::Glyph *GameFont::Impl::glyphFor(std::uint32_t codepoint)
    {
        const auto existing = glyphs.find(codepoint);
        if (existing != glyphs.end()) { return &existing->second; }
        if (atlasUnavailable) { return nullptr; }

        const int glyphIndex = face.glyphIndex(codepoint);
        if (glyphIndex == 0)
        {
            ensureNotdefGlyph();
            return notdefReady ? &notdefGlyph : nullptr;
        }

        Glyph glyph;
        int advanceUnits = 0;
        int leftSideBearing = 0;
        stbtt_GetGlyphHMetrics(&face.info, glyphIndex, &advanceUnits, &leftSideBearing);
        glyph.advance = face.advancePxFromUnits(advanceUnits);

        int x0 = 0;
        int y0 = 0;
        int x1 = 0;
        int y1 = 0;
        stbtt_GetGlyphBitmapBox(&face.info, glyphIndex, face.scale, face.scale, &x0, &y0, &x1, &y1);
        if (!rasterizeGlyph(glyphIndex, x0, y0, x1, y1, glyph))
        {
            if (atlasUnavailable) { return nullptr; }
            glyph.inAtlas = false;
            glyph.drawBox = true; // fall back to a visible box for this glyph
        }
        // Note: rasterizeGlyph() may have cleared the cache (atlas restart); the
        // glyph we build here is new, so emplacing it afterwards is safe.
        const auto inserted = glyphs.emplace(codepoint, std::move(glyph));
        return &inserted.first->second;
    }

    // ---- fallback box ---------------------------------------------------------

    TextureHandle GameFont::Impl::fallbackTextureForBoxes()
    {
        if (fallbackTexture == kInvalidTexture && renderer != nullptr)
        {
            const std::uint8_t white[4] = {255u, 255u, 255u, 255u};
            fallbackTexture =
                    renderer->createTextureFromMemory(textureName + "#box", white, 1, 1);
        }
        return fallbackTexture;
    }

    void GameFont::Impl::drawFallbackBox(Renderer2D &renderer, const Rect &box, Color color)
    {
        const TextureHandle texture = fallbackTextureForBoxes();
        if (texture == kInvalidTexture)
        {
            return; // renderer unavailable: draw nothing (documented fallback)
        }
        const float thickness = std::max(1.0f, std::round(box.h * 0.08f));
        const Rect source{0.0f, 0.0f, 1.0f, 1.0f};
        renderer.drawSprite(texture, Rect{box.x, box.y, box.w, thickness}, source, color);
        renderer.drawSprite(texture, Rect{box.x, box.y + box.h - thickness, box.w, thickness}, source,
                            color);
        renderer.drawSprite(texture, Rect{box.x, box.y, thickness, box.h}, source, color);
        renderer.drawSprite(texture, Rect{box.x + box.w - thickness, box.y, thickness, box.h}, source,
                            color);
    }

    // ---- drawing --------------------------------------------------------------

    void GameFont::Impl::drawString(Renderer2D &renderer, std::string_view text, float originX,
                                    float baselineY, Color color, float scale)
    {
        const float lineAdvance = face.lineHeightPx * scale;
        float pen = 0.0f;
        float baseline = baselineY;
        std::uint32_t previousCodepoint = 0;
        std::size_t offset = 0;

        while (offset < text.size())
        {
            const core::Utf8Codepoint decoded = core::decode(text, offset);
            if (decoded.length == 0) { break; }
            offset += decoded.length;
            if (!decoded.valid)
            {
                previousCodepoint = 0;
                continue;
            }
            const std::uint32_t codepoint = decoded.codepoint;

            if (codepoint == '\r') { continue; }
            if (isNewlineCodepoint(codepoint))
            {
                baseline += lineAdvance;
                pen = 0.0f;
                previousCodepoint = 0;
                continue;
            }
            if (isTabCodepoint(codepoint))
            {
                pen += tabStopAdvance(pen, face.tabWidth(scale));
                previousCodepoint = 0;
                continue;
            }
            if (previousCodepoint != 0) { pen += face.kernPx(previousCodepoint, codepoint) * scale; }

            if (!isWhitespaceCodepoint(codepoint))
            {
                const Glyph *glyph = glyphFor(codepoint);
                if (glyph == nullptr) { if (atlasUnavailable) { return; } } else if (glyph->inAtlas)
                {
                    // Integer positions keep 1:1 glyphs crisp; the sprite rect is
                    // snapped individually (not the pen) so advances stay exact.
                    const float x = snapToPixel(originX + pen + static_cast<float>(glyph->xoffset) * scale);
                    const float y = snapToPixel(baseline + static_cast<float>(glyph->yoffset) * scale);
                    const Rect destination{
                        x, y, static_cast<float>(glyph->bitmapWidth) * scale,
                        static_cast<float>(glyph->bitmapHeight) * scale
                    };
                    renderer.drawSprite(glyph->texture, destination, glyph->source, color);
                } else if (glyph->drawBox)
                {
                    const float cellWidth =
                            std::max(face.advancePx(codepoint) * scale, face.lineHeightPx * scale * 0.5f);
                    const Rect box{
                        snapToPixel(originX + pen), snapToPixel(baseline - face.ascentPx * scale),
                        cellWidth, face.lineHeightPx * scale
                    };
                    drawFallbackBox(renderer, box, color);
                }
            }

            pen += face.advancePx(codepoint) * scale;
            previousCodepoint = codepoint;
        }
    }

    // ===========================================================================
    // GameFont — public API
    // ===========================================================================

    GameFont::GameFont() : impl_(std::make_unique<Impl>()) { impl_->error = "font is not loaded"; }

    GameFont::~GameFont() = default;

    GameFont::GameFont(GameFont &&) noexcept = default;

    GameFont &GameFont::operator=(GameFont &&) noexcept = default;

    bool GameFont::valid() const noexcept { return impl_ != nullptr && impl_->valid; }

    const std::string &GameFont::error() const noexcept
    {
        static const std::string kNoFont = "font is not loaded";
        return impl_ != nullptr ? impl_->error : kNoFont;
    }

    float GameFont::lineHeight(float scale) const noexcept
    {
        return impl_ != nullptr && impl_->valid ? impl_->face.lineHeightPx * scale : 0.0f;
    }

    float GameFont::ascent(float scale) const noexcept
    {
        return impl_ != nullptr && impl_->valid ? impl_->face.ascentPx * scale : 0.0f;
    }

    float GameFont::descent(float scale) const noexcept
    {
        return impl_ != nullptr && impl_->valid ? impl_->face.descentPx * scale : 0.0f;
    }

    float GameFont::measureText(std::string_view utf8, float scale) const
    {
        if (impl_ == nullptr || !impl_->valid || !(scale > 0.0f)) { return 0.0f; }
        const std::vector<Line> lines = layoutLines(impl_->face, utf8, scale, 0.0f);
        float widest = 0.0f;
        for (const Line &line: lines) { widest = std::max(widest, line.width); }
        return widest;
    }

    int GameFont::countLines(std::string_view utf8, float scale, float maxWidth) const
    {
        if (impl_ == nullptr || !impl_->valid || !(scale > 0.0f)) { return 0; }
        return static_cast<int>(layoutLines(impl_->face, utf8, scale, maxWidth).size());
    }

    void GameFont::drawText(Renderer2D &renderer, std::string_view utf8, Vec2f position, Color color,
                            float scale) const
    {
        if (impl_ == nullptr || !impl_->valid || !(scale > 0.0f) || utf8.empty()) { return; }
        // Atlas textures are renderer-owned: the renderer passed here must be the
        // one the FontLibrary was constructed with. Drawing only happens while a
        // frame is being recorded (drawSprite is a no-op otherwise).
        if (impl_->renderer == nullptr || &renderer != impl_->renderer) { return; }
        if (!renderer.frameActive() || impl_->atlasUnavailable) { return; }
        impl_->drawString(renderer, utf8, position.x, position.y + impl_->face.ascentPx * scale, color,
                          scale);
        (void) impl_->flushPendingUploads();
    }

    Rect GameFont::drawWrappedText(Renderer2D &renderer, std::string_view utf8, Vec2f position,
                                   float maxWidth, Color color, float scale, float lineSpacing) const
    {
        Rect bounds{position.x, position.y, 0.0f, 0.0f};
        if (impl_ == nullptr || !impl_->valid || !(scale > 0.0f)) { return bounds; }
        const float spacing = lineSpacing > 0.0f ? std::min(lineSpacing, 10.0f) : 1.0f;
        const std::vector<Line> lines = layoutLines(impl_->face, utf8, scale, maxWidth);
        const float lineAdvance = impl_->face.lineHeightPx * scale * spacing;
        for (const Line &line: lines) { bounds.w = std::max(bounds.w, line.width); }
        if (!lines.empty())
        {
            bounds.h = impl_->face.lineHeightPx * scale + static_cast<float>(lines.size() - 1u) * lineAdvance;
        }

        if (impl_->renderer == nullptr || &renderer != impl_->renderer)
        {
            return bounds; // measured box only
        }
        if (!renderer.frameActive() || impl_->atlasUnavailable) { return bounds; }
        float baseline = position.y + impl_->face.ascentPx * scale;
        for (const Line &line: lines)
        {
            if (line.endByte > line.beginByte)
            {
                impl_->drawString(renderer, utf8.substr(line.beginByte, line.endByte - line.beginByte),
                                  position.x, baseline, color, scale);
            }
            baseline += lineAdvance;
        }
        (void) impl_->flushPendingUploads();
        return bounds;
    }

    void GameFont::drawTextShadowed(Renderer2D &renderer, std::string_view utf8, Vec2f position,
                                    Color color, float scale, Color shadow)
    {
        if (impl_ == nullptr || !impl_->valid || !(scale > 0.0f)) { return; }
        const float offset = std::max(1.0f, std::round(scale));
        drawText(renderer, utf8, Vec2f{position.x + offset, position.y + offset}, shadow, scale);
        drawText(renderer, utf8, position, color, scale);
    }

    bool GameFont::hasGlyph(std::uint32_t codepoint) const
    {
        return impl_ != nullptr && impl_->valid && impl_->face.hasGlyph(codepoint);
    }

    // ===========================================================================
    // FontLibrary
    // ===========================================================================

    struct FontLibrary::Impl
    {
        Renderer2D *renderer{nullptr};
        std::unordered_map<std::string, std::unique_ptr<GameFont> > fonts{};
        std::string lastError{};

        [[nodiscard]] std::filesystem::path canonicalize(const std::filesystem::path &file) const
        {
            std::error_code error;
            std::filesystem::path canonical = std::filesystem::weakly_canonical(file, error);
            if (error)
            {
                canonical = std::filesystem::absolute(file, error);
                if (error) { return file.lexically_normal(); }
            }
            return canonical.lexically_normal();
        }

        // Cache key = canonical path + pixel size. pixelArt/hinting are rasterization
        // options of the *first* load of a given size; this matches the header
        // contract ("cached per (file, pixelSize)").
        [[nodiscard]] static std::string cacheKey(const std::filesystem::path &canonical, int pixelSize)
        {
            return canonical.generic_string() + "#" + std::to_string(pixelSize);
        }
    };

    FontLibrary::FontLibrary(Renderer2D &renderer) : impl_(std::make_unique<Impl>()) { impl_->renderer = &renderer; }

    FontLibrary::~FontLibrary() = default;

    GameFont *FontLibrary::load(const FontRequest &request)
    {
        impl_->lastError.clear();
        if (request.pixelSize <= 0)
        {
            impl_->lastError = "font pixel size must be positive";
            return nullptr;
        }
        if (request.file.empty())
        {
            impl_->lastError = "font file path is empty";
            return nullptr;
        }

        const std::filesystem::path canonical = impl_->canonicalize(request.file);
        const std::string key = Impl::cacheKey(canonical, request.pixelSize);
        const auto cached = impl_->fonts.find(key);
        if (cached != impl_->fonts.end()) { return cached->second.get(); }

        std::error_code fileError;
        if (!std::filesystem::is_regular_file(canonical, fileError))
        {
            impl_->lastError = "font file not found: " + canonical.string();
            return nullptr;
        }

        auto font = std::make_unique<GameFont>();
        font->impl_ = std::make_unique<GameFont::Impl>();
        font->impl_->renderer = impl_->renderer;

        std::string error;
        if (!font->impl_->initialize(request, canonical, &error))
        {
            impl_->lastError = error.empty() ? "failed to load font: " + canonical.string() : error;
            VSTG_LOG_WARN("vstg::gfx::FontLibrary: %s", impl_->lastError.c_str());
            return nullptr;
        }

        GameFont * raw = font.get();
        impl_->fonts.emplace(key, std::move(font));
        return raw;
    }

    GameFont *FontLibrary::load(const std::filesystem::path &file, int pixelSize, bool pixelArt)
    {
        FontRequest request;
        request.file = file;
        request.pixelSize = pixelSize;
        request.pixelArt = pixelArt;
        return load(request);
    }

    GameFont *FontLibrary::find(const std::filesystem::path &file, int pixelSize) const
    {
        if (file.empty() || pixelSize <= 0) { return nullptr; }
        const std::filesystem::path canonical = impl_->canonicalize(file);
        const auto cached = impl_->fonts.find(Impl::cacheKey(canonical, pixelSize));
        return cached != impl_->fonts.end() ? cached->second.get() : nullptr;
    }

    void FontLibrary::clear()
    {
        // Atlas textures are owned by the renderer and have no public destroy hook;
        // they live until the renderer shuts down. This only drops CPU-side state.
        impl_->fonts.clear();
        impl_->lastError.clear();
    }

    const std::string &FontLibrary::lastError() const noexcept { return impl_->lastError; }
} // namespace vstg::gfx
