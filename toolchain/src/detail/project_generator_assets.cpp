// Project generator: starter binary assets.
//
// Generated projects reference eight PNG textures from their schema-v2 content
// and four WAV files from their audio library documents.  Rather than shipping
// a binary art pack, the generator paints deterministic procedural art and
// synthesizes short PCM music/SFX, so a fresh project is complete (and has no
// missing-asset warnings) with zero external files.

#include "detail/project_generator_detail.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "vstg/toolchains/crc32.hpp"

namespace vstg::toolchains::detail
{
    namespace
    {
        constexpr float kPi = 3.14159265358979323846f;

        // ---------------------------------------------------------------------------
        // PNG encoding (RGBA8, stored/uncompressed deflate stream)
        // ---------------------------------------------------------------------------

        void appendBigEndian32(std::string &out, std::uint32_t value)
        {
            out.push_back(static_cast<char>((value >> 24) & 0xFFu));
            out.push_back(static_cast<char>((value >> 16) & 0xFFu));
            out.push_back(static_cast<char>((value >> 8) & 0xFFu));
            out.push_back(static_cast<char>(value & 0xFFu));
        }

        void appendLittleEndian16(std::string &out, std::uint16_t value)
        {
            out.push_back(static_cast<char>(value & 0xFFu));
            out.push_back(static_cast<char>((value >> 8) & 0xFFu));
        }

        void appendLittleEndian32(std::string &out, std::uint32_t value)
        {
            out.push_back(static_cast<char>(value & 0xFFu));
            out.push_back(static_cast<char>((value >> 8) & 0xFFu));
            out.push_back(static_cast<char>((value >> 16) & 0xFFu));
            out.push_back(static_cast<char>((value >> 24) & 0xFFu));
        }

        void appendPngChunk(std::string &png, const char type[4], const std::string &data)
        {
            appendBigEndian32(png, static_cast<std::uint32_t>(data.size()));
            const std::size_t crcStart = png.size();
            png.append(type, 4);
            png.append(data);
            const std::uint32_t crc =
                    crc32(png.data() + crcStart, png.size() - crcStart);
            appendBigEndian32(png, crc);
        }

        std::uint32_t adler32(const std::string &bytes)
        {
            constexpr std::uint32_t kModulo = 65521u;
            std::uint32_t a = 1u;
            std::uint32_t b = 0u;
            for (const unsigned char byte: bytes)
            {
                a = (a + byte) % kModulo;
                b = (b + a) % kModulo;
            }
            return (b << 16) | a;
        }

        // zlib stream wrapping a stored (uncompressed) deflate stream.
        std::string zlibStore(const std::string &raw)
        {
            std::string out;
            out.push_back(static_cast<char>(0x78)); // CMF: deflate, 32K window
            out.push_back(static_cast<char>(0x01)); // FLG: no dict, fastest
            constexpr std::size_t kBlockSize = 65535;
            std::size_t offset = 0;
            do
            {
                const std::size_t remaining = raw.size() - offset;
                const std::size_t block = remaining > kBlockSize ? kBlockSize : remaining;
                const bool finalBlock = offset + block >= raw.size();
                out.push_back(static_cast<char>(finalBlock ? 1 : 0));
                appendLittleEndian16(out, static_cast<std::uint16_t>(block));
                appendLittleEndian16(out, static_cast<std::uint16_t>(~static_cast<std::uint16_t>(block)));
                out.append(raw, offset, block);
                offset += block;
            } while (offset < raw.size());
            appendBigEndian32(out, adler32(raw));
            return out;
        }

        std::string encodePng(int width, int height, const std::vector<std::uint8_t> &rgba)
        {
            std::string raw;
            raw.reserve(static_cast<std::size_t>(height) * (1 + static_cast<std::size_t>(width) * 4));
            for (int y = 0; y < height; ++y)
            {
                raw.push_back(static_cast<char>(0)); // filter type: none
                const std::size_t row = static_cast<std::size_t>(y) * static_cast<std::size_t>(width) * 4;
                raw.append(reinterpret_cast<const char *>(rgba.data() + row),
                           static_cast<std::size_t>(width) * 4);
            }

            std::string png("\x89PNG\r\n\x1a\n", 8);
            std::string ihdr;
            appendBigEndian32(ihdr, static_cast<std::uint32_t>(width));
            appendBigEndian32(ihdr, static_cast<std::uint32_t>(height));
            ihdr.push_back(static_cast<char>(8)); // bit depth
            ihdr.push_back(static_cast<char>(6)); // color type: RGBA
            ihdr.push_back(static_cast<char>(0)); // compression
            ihdr.push_back(static_cast<char>(0)); // filter
            ihdr.push_back(static_cast<char>(0)); // interlace
            appendPngChunk(png, "IHDR", ihdr);
            appendPngChunk(png, "IDAT", zlibStore(raw));
            appendPngChunk(png, "IEND", {});
            return png;
        }

        // ---------------------------------------------------------------------------
        // Procedural painting
        // ---------------------------------------------------------------------------

        struct Rgba
        {
            std::uint8_t r{0};
            std::uint8_t g{0};
            std::uint8_t b{0};
            std::uint8_t a{0};
        };

        Rgba rgba(float r, float g, float b, float a = 1.0f)
        {
            const auto clamp01 = [](float value)
            {
                return static_cast<std::uint8_t>(std::lround(std::max(0.0f, std::min(1.0f, value)) * 255.0f));
            };
            return Rgba{clamp01(r), clamp01(g), clamp01(b), clamp01(a)};
        }

        Rgba mix(const Rgba &a, const Rgba &b, float t)
        {
            const auto blend = [t](std::uint8_t left, std::uint8_t right)
            {
                return static_cast<std::uint8_t>(std::lround(static_cast<float>(left) * (1.0f - t) +
                                                             static_cast<float>(right) * t));
            };
            return Rgba{blend(a.r, b.r), blend(a.g, b.g), blend(a.b, b.b), blend(a.a, b.a)};
        }

        using PaintFn = std::function<Rgba(float x, float y)>;

        std::string paintPng(int width, int height, const PaintFn &paint)
        {
            std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4);
            for (int y = 0; y < height; ++y)
            {
                for (int x = 0; x < width; ++x)
                {
                    const float nx = (static_cast<float>(x) + 0.5f) / static_cast<float>(width);
                    const float ny = (static_cast<float>(y) + 0.5f) / static_cast<float>(height);
                    const Rgba value = paint(nx, ny);
                    const std::size_t index =
                    (static_cast<std::size_t>(y) * static_cast<std::size_t>(width) + static_cast<std::size_t>(
                         x)) * 4;
                    pixels[index + 0] = value.r;
                    pixels[index + 1] = value.g;
                    pixels[index + 2] = value.b;
                    pixels[index + 3] = value.a;
                }
            }
            return encodePng(width, height, pixels);
        }

        float length2(float x, float y) { return std::sqrt(x * x + y * y); }

        Rgba transparent() { return Rgba{0, 0, 0, 0}; }

        // A player ship silhouette with wings and an engine glow.
        std::string paintPlayerShip(bool focused)
        {
            return paintPng(64, 64, [focused](float x, float y)
            {
                const float cx = x - 0.5f;
                const float cy = y - 0.5f;
                // Fuselage: narrow vertical diamond.
                const float body = std::abs(cx) / 0.16f + std::abs(cy) / 0.40f;
                if (body <= 1.0f)
                {
                    const Rgba base = rgba(0.95f, 0.35f, 0.45f, 1.0f);
                    const Rgba highlight = rgba(1.0f, 0.85f, 0.85f, 1.0f);
                    return mix(base, highlight, std::max(0.0f, 1.0f - body * 1.6f));
                }
                // Wings: swept rectangles.
                if (cy > -0.10f && cy < 0.28f)
                {
                    const float spread = 0.12f + (cy + 0.10f) * 0.9f;
                    if (std::abs(cx) > 0.12f && std::abs(cx) < spread) { return rgba(0.75f, 0.22f, 0.38f, 1.0f); }
                }
                // Engine flame.
                if (std::abs(cx) < 0.09f && cy > 0.34f && cy < 0.47f)
                {
                    const float t = (cy - 0.34f) / 0.13f;
                    return rgba(0.5f + 0.5f * t, 0.85f - 0.5f * t, 1.0f, 1.0f - t * 0.7f);
                }
                if (focused)
                {
                    const float ring = std::abs(length2(cx, cy) - 0.42f);
                    if (ring < 0.015f) { return rgba(0.4f, 0.95f, 1.0f, 0.9f); }
                }
                return transparent();
            });
        }

        std::string paintBulletOrb()
        {
            return paintPng(32, 32, [](float x, float y)
            {
                const float distance = length2(x - 0.5f, y - 0.5f) * 2.0f;
                if (distance > 1.0f) { return transparent(); }
                const Rgba edge = rgba(0.95f, 0.18f, 0.45f, 1.0f);
                const Rgba core = rgba(1.0f, 0.95f, 0.95f, 1.0f);
                const Rgba colour = mix(core, edge, distance);
                return Rgba{
                    colour.r, colour.g, colour.b,
                    static_cast<std::uint8_t>(std::lround((1.0f - distance * distance) * 255.0f))
                };
            });
        }

        std::string paintPlayerBullet()
        {
            return paintPng(24, 24, [](float x, float y)
            {
                const float cx = x - 0.5f;
                const float cy = y - 0.5f;
                // Narrow vertical shot with a bright core.
                const float body = std::abs(cx) * 3.4f + std::abs(cy) * 1.0f;
                if (body > 1.0f) { return transparent(); }
                return mix(rgba(1.0f, 0.95f, 1.0f, 1.0f), rgba(0.95f, 0.35f, 0.55f, 1.0f), body);
            });
        }

        std::string paintEnemyFairy()
        {
            return paintPng(48, 48, [](float x, float y)
            {
                const float cx = x - 0.5f;
                const float cy = y - 0.5f;
                const float diamond = std::abs(cx) * 1.6f + std::abs(cy) * 1.2f;
                if (diamond <= 0.55f)
                {
                    return mix(rgba(0.35f, 0.9f, 1.0f, 1.0f), rgba(1.0f, 1.0f, 1.0f, 1.0f),
                               std::max(0.0f, 1.0f - diamond * 1.7f));
                }
                // Wings.
                const float wingX = std::abs(cx) - 0.30f;
                if (std::abs(cy) < 0.18f && wingX > -0.18f && wingX < 0.06f) { return rgba(0.55f, 0.85f, 1.0f, 0.75f); }
                return transparent();
            });
        }

        std::string paintBoss()
        {
            return paintPng(96, 96, [](float x, float y)
            {
                const float cx = x - 0.5f;
                const float cy = y - 0.5f;
                const float distance = length2(cx, cy) * 2.0f;
                if (distance <= 0.85f)
                {
                    const Rgba interior = mix(rgba(0.55f, 0.2f, 0.75f, 1.0f), rgba(0.15f, 0.05f, 0.25f, 1.0f),
                                              distance);
                    return interior;
                }
                // Crown spikes.
                const float angle = std::atan2(cy, cx);
                const float spike = 0.85f + 0.15f * std::cos(angle * 8.0f);
                if (distance <= spike && distance > 0.75f) { return rgba(0.85f, 0.45f, 1.0f, 0.95f); }
                return transparent();
            });
        }

        std::string paintStars()
        {
            return paintPng(256, 256, [](float x, float y)
            {
                Rgba colour = mix(rgba(0.03f, 0.02f, 0.09f, 1.0f), rgba(0.10f, 0.05f, 0.2f, 1.0f), y);
                // Tileable sparse stars: deterministic hash of the 4x4 cell grid.
                const int cellX = static_cast<int>(x * 16.0f);
                const int cellY = static_cast<int>(y * 16.0f);
                const auto hash = static_cast<std::uint32_t>(cellX * 73856093) ^
                                  static_cast<std::uint32_t>(cellY * 19349663);
                if ((hash % 11u) == 0u)
                {
                    const float starX = (static_cast<float>(cellX) + static_cast<float>(hash % 100u) / 100.0f) / 16.0f;
                    const float starY =
                            (static_cast<float>(cellY) + static_cast<float>((hash >> 8) % 100u) / 100.0f) / 16.0f;
                    const float distance = length2(x - starX, y - starY) * 16.0f;
                    if (distance < 0.06f) { return rgba(1.0f, 0.95f, 0.9f, 0.9f); }
                }
                // Subtle nebula band.
                const float band = std::exp(-std::pow((y - 0.55f) / 0.18f, 2.0f)) * 0.35f;
                return mix(colour, rgba(0.35f, 0.15f, 0.55f, 1.0f), band);
            });
        }

        std::string paintPortrait(bool boss)
        {
            return paintPng(192, 256, [boss](float x, float y)
            {
                const float cx = x - 0.5f;
                // Head.
                const float headDistance = length2(cx * 1.35f, (y - 0.28f) * 1.1f) * 2.0f;
                if (headDistance < 0.40f)
                {
                    return mix(rgba(1.0f, 0.88f, 0.80f, 1.0f), rgba(0.95f, 0.78f, 0.70f, 1.0f),
                               headDistance * 0.8f);
                }
                // Hair.
                if (y < 0.30f && std::abs(cx) < 0.30f)
                {
                    return boss ? rgba(0.35f, 0.15f, 0.5f, 1.0f) : rgba(0.22f, 0.10f, 0.12f, 1.0f);
                }
                // Shoulders / dress.
                const float body = std::abs(cx) / (0.16f + (y - 0.38f) * 0.55f);
                if (y > 0.38f && body < 1.0f)
                {
                    return boss ? rgba(0.45f, 0.16f, 0.6f, 1.0f) : rgba(0.85f, 0.25f, 0.4f, 1.0f);
                }
                // Long hair strands.
                if (y > 0.25f && y < 0.62f && std::abs(cx) > 0.22f && std::abs(cx) < 0.34f)
                {
                    return boss ? rgba(0.3f, 0.12f, 0.45f, 1.0f) : rgba(0.20f, 0.08f, 0.10f, 1.0f);
                }
                return transparent();
            });
        }

        // ---------------------------------------------------------------------------
        // WAV synthesis (mono, 16-bit PCM)
        // ---------------------------------------------------------------------------

        std::string encodeWav(const std::vector<float> &samples, std::uint32_t sampleRate)
        {
            const std::uint32_t dataBytes = static_cast<std::uint32_t>(samples.size()) * 2u;
            std::string wav;
            wav.reserve(44u + dataBytes);
            wav += "RIFF";
            appendLittleEndian32(wav, 36u + dataBytes);
            wav += "WAVE";
            wav += "fmt ";
            appendLittleEndian32(wav, 16u); // PCM chunk size
            appendLittleEndian16(wav, 1u); // audio format: PCM
            appendLittleEndian16(wav, 1u); // channels: mono
            appendLittleEndian32(wav, sampleRate);
            appendLittleEndian32(wav, sampleRate * 2u); // byte rate
            appendLittleEndian16(wav, 2u); // block align
            appendLittleEndian16(wav, 16u); // bits per sample
            wav += "data";
            appendLittleEndian32(wav, dataBytes);
            for (const float sample: samples)
            {
                const float clamped = std::max(-1.0f, std::min(1.0f, sample));
                const auto value = static_cast<std::int16_t>(std::lround(clamped * 32767.0f));
                appendLittleEndian16(wav, static_cast<std::uint16_t>(value));
            }
            return wav;
        }

        float noteFrequency(int midiNote)
        {
            return 440.0f * std::pow(2.0f, (static_cast<float>(midiNote) - 69.0f) / 12.0f);
        }

        // Synthesizes a short loopable chiptune: `bass` roots, `arp` arpeggio notes.
        std::string synthesizeMusic(const std::vector<int> &bass, const std::vector<int> &arp,
                                    float bpm, float seconds, float brightness)
        {
            constexpr std::uint32_t kSampleRate = 22050;
            const std::size_t total = static_cast<std::size_t>(kSampleRate * seconds);
            std::vector<float> samples(total, 0.0f);
            const float secondsPerBeat = 60.0f / bpm;
            const float arpStep = secondsPerBeat / 2.0f;
            for (std::size_t index = 0; index < total; ++index)
            {
                const float time = static_cast<float>(index) / static_cast<float>(kSampleRate);
                const std::size_t bassStep = static_cast<std::size_t>(time / (secondsPerBeat * 2.0f));
                const std::size_t arpIndex = static_cast<std::size_t>(time / arpStep);
                if (bass.empty() || arp.empty()) { continue; }
                const int bassNote = bass[bassStep % bass.size()];
                const int arpNote = arp[arpIndex % arp.size()];
                const float bassPhase = time * noteFrequency(bassNote);
                const float arpPhase = time * noteFrequency(arpNote);
                const float bassEnvelope = std::exp(-std::fmod(time, secondsPerBeat * 2.0f) * 1.6f);
                const float arpEnvelope = std::exp(-std::fmod(time, arpStep) * 9.0f);
                float value = 0.0f;
                value += std::sin(2.0f * static_cast<float>(kPi) * bassPhase) * 0.28f * bassEnvelope;
                value += std::sin(2.0f * static_cast<float>(kPi) * arpPhase) * 0.16f * arpEnvelope;
                value += std::sin(2.0f * static_cast<float>(kPi) * arpPhase * 2.0f) * brightness * 0.08f *
                        arpEnvelope;
                // Soft triangle-ish pad.
                value += std::sin(2.0f * static_cast<float>(kPi) * bassPhase * 0.5f) * 0.06f;
                samples[index] = value;
            }
            return encodeWav(samples, kSampleRate);
        }

        std::string synthesizeShot()
        {
            constexpr std::uint32_t kSampleRate = 22050;
            constexpr float kSeconds = 0.09f;
            const std::size_t total = static_cast<std::size_t>(kSampleRate * kSeconds);
            std::vector<float> samples(total, 0.0f);
            for (std::size_t index = 0; index < total; ++index)
            {
                const float time = static_cast<float>(index) / static_cast<float>(kSampleRate);
                const float progress = time / kSeconds;
                const float frequency = 1400.0f * (1.0f - progress * 0.8f);
                const float envelope = std::exp(-progress * 8.0f);
                samples[index] = std::sin(2.0f * static_cast<float>(kPi) * frequency * time) * envelope * 0.45f;
            }
            return encodeWav(samples, kSampleRate);
        }

        // ---------------------------------------------------------------------------
        // Starter file list
        // ---------------------------------------------------------------------------

        const char *kTexturesReadme = R"VSTGTEX(# Textures

Starter art generated by the VulkanSTG_Designer toolchain.  Replace the PNGs
with your own art; a texture name is the file stem, so `player_ship.png`
provides the texture name `player_ship`.

The generated content references:

* `player_ship`, `player_ship_focus` - the player character
* `portrait_player`, `portrait_boss` - dialogue/story portraits
* `bullet_orb` - the starter bullet shape / sprite
* `bullet_player` - player shots (engine default shot sprite)
* `enemy_fairy` - stage wave enemies
* `boss_night` - the boss
* `bg_stars` - the background layer (tiles horizontally/vertically)

Keep the names when replacing files, or update the JSON documents that
reference them.
)VSTGTEX";
    } // namespace

    void buildAssetFiles(const ProjectSpec &spec, const std::string &gameId,
                         std::vector<GeneratedFile> &out)
    {
        (void) gameId;

        // The empty template references no starter art: its content tree only has
        // the boot screens (backgrounds/bg_default.json has no texture layers).
        ProjectTemplate templateKind = ProjectTemplate::Starter;
        (void) parseProjectTemplate(spec.templateName, templateKind);
        if (templateKind == ProjectTemplate::Empty) { return; }

        out.push_back(GeneratedFile{
            std::filesystem::path("Content/textures/README.md"),
            std::string(kTexturesReadme)
        });
        const auto addTexture = [&out](const char *name, std::string bytes)
        {
            out.push_back(GeneratedFile{
                std::filesystem::path("Content/textures") / name,
                std::move(bytes)
            });
        };
        addTexture("player_ship.png", paintPlayerShip(false));
        addTexture("player_ship_focus.png", paintPlayerShip(true));
        addTexture("bullet_orb.png", paintBulletOrb());
        addTexture("bullet_player.png", paintPlayerBullet());
        addTexture("enemy_fairy.png", paintEnemyFairy());
        addTexture("boss_night.png", paintBoss());
        addTexture("bg_stars.png", paintStars());
        addTexture("portrait_player.png", paintPortrait(false));
        addTexture("portrait_boss.png", paintPortrait(true));

        const auto addAudio = [&out](const char *relativePath, std::string bytes)
        {
            out.push_back(GeneratedFile{std::filesystem::path(relativePath), std::move(bytes)});
        };
        addAudio("Content/audio/bgm/night_theme.wav",
                 synthesizeMusic({48, 55, 53, 50}, {60, 64, 67, 72, 67, 64, 60, 55}, 92.0f, 4.0f, 0.5f));
        addAudio("Content/audio/bgm/battle_theme.wav",
                 synthesizeMusic({40, 40, 43, 45}, {64, 67, 72, 67, 64, 60, 64, 67}, 150.0f, 4.0f, 0.9f));
        addAudio("Content/audio/bgm/boss_theme.wav",
                 synthesizeMusic({36, 38, 36, 41}, {60, 63, 67, 70, 63, 67, 72, 67}, 168.0f, 4.0f, 1.0f));
        addAudio("Content/audio/sfx/shot.wav", synthesizeShot());
    }
} // namespace vstg::toolchains::detail
