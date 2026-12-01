#include "vstg/toolchains/project_scaffold.hpp"

#include <cctype>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "vstg/toolchains/error.hpp"
#include "vstg/toolchains/file_util.hpp"
#include "vstg/toolchains/path_util.hpp"
#include "vstg/toolchains/string_util.hpp"

namespace vstg::toolchains
{
    namespace
    {
        using ordered_json = nlohmann::ordered_json;

        std::string dumpJson(const ordered_json &document) { return document.dump(2) + "\n"; }

        bool isPlainIdCharacter(char c)
        {
            const auto byte = static_cast<unsigned char>(c);
            return std::isalnum(byte) != 0 || c == '_' || c == '.' || c == '-';
        }

        void validateId(const std::string &id, const char *what)
        {
            if (id.empty()) { fail(ErrorKind::Usage, std::string(what) + " must not be empty"); }
            if (id.size() > 64) { fail(ErrorKind::Usage, std::string(what) + " is longer than 64 characters"); }
            for (const char c: id)
            {
                if (!isPlainIdCharacter(c))
                {
                    fail(ErrorKind::Usage, std::string(what) + " \"" + id +
                                           "\" must contain only ASCII letters, digits, '_', '.' or '-'");
                }
            }
        }

        void validatePositive(int value, const char *what)
        {
            if (value <= 0) { fail(ErrorKind::Usage, std::string(what) + " must be greater than zero"); }
        }

        struct ScaffoldFile
        {
            std::string relativePath;
            std::string contents;
        };

        ordered_json makeGame(const ScaffoldOptions &options, const std::string &gameId)
        {
            ordered_json game;
            game["formatVersion"] = 1;
            game["id"] = gameId;
            game["title"] = options.name;
            game["logicalWidth"] = options.logicalWidth;
            game["logicalHeight"] = options.logicalHeight;
            game["tickRate"] = options.tickRate;
            game["characters"] = ordered_json::array({options.characterId});
            game["stages"] = ordered_json::array({options.stageId});
            return game;
        }

        ordered_json makeCharacter(const ScaffoldOptions &options)
        {
            ordered_json character;
            character["formatVersion"] = 1;
            character["id"] = options.characterId;
            character["name"] = "Player";
            character["sprite"] = "player_ship";
            character["focusSprite"] = "player_ship_focus";
            character["speed"] = 4.2;
            character["focusSpeed"] = 2.2;
            character["hitbox"] = 3.0;
            character["lives"] = 3;
            character["bombs"] = 3;

            ordered_json shot;
            shot["sprite"] = "bullet_player";
            shot["damage"] = 1.0;
            shot["cooldown"] = 4;
            shot["streams"] = 2;
            shot["spread"] = 8.0;
            shot["speed"] = 14.0;
            shot["color"] = ordered_json::array({1.0, 0.45, 0.55, 1.0});
            character["shot"] = shot;

            ordered_json bomb;
            bomb["duration"] = 180;
            bomb["radius"] = 280.0;
            character["bomb"] = bomb;
            return character;
        }

        ordered_json makeBackground(const ScaffoldOptions &options)
        {
            ordered_json background;
            background["formatVersion"] = 1;
            background["id"] = options.backgroundId;
            background["name"] = "Night Sky";
            background["topColor"] = ordered_json::array({0.03, 0.02, 0.08, 1.0});
            background["bottomColor"] = ordered_json::array({0.10, 0.04, 0.16, 1.0});

            ordered_json stars;
            stars["count"] = 90;
            stars["speed"] = 18.0;
            stars["color"] = ordered_json::array({1.0, 0.9, 0.8, 0.7});
            background["stars"] = stars;

            ordered_json layer;
            layer["texture"] = "bg_stars";
            layer["scroll"] = ordered_json::array({0.0, 0.15});
            layer["repeat"] = true;
            layer["alpha"] = 0.85;
            layer["tint"] = ordered_json::array({0.7, 0.5, 0.9, 1.0});
            background["layers"] = ordered_json::array({layer});
            return background;
        }

        ordered_json makeDialogue(const ScaffoldOptions &options)
        {
            ordered_json dialogue;
            dialogue["formatVersion"] = 1;
            dialogue["id"] = options.dialogueId;

            ordered_json line;
            line["speaker"] = "Player";
            line["portrait"] = "portrait_player";
            line["side"] = "left";
            line["text"] = "The night sky is full of bullets...";
            line["duration"] = 150;
            dialogue["lines"] = ordered_json::array({line});
            return dialogue;
        }

        ordered_json makePattern(const ScaffoldOptions &options)
        {
            ordered_json pattern;
            pattern["formatVersion"] = 1;
            pattern["id"] = options.patternId;
            pattern["name"] = "Opening Fan";
            pattern["loop"] = false;

            ordered_json bullet;
            bullet["sprite"] = "bullet_orb_red";
            bullet["color"] = ordered_json::array({1.0, 0.35, 0.35, 1.0});
            bullet["size"] = 12.0;
            bullet["hitbox"] = 2.6;
            bullet["grazeRadius"] = 10.0;
            bullet["lifetime"] = 420;

            ordered_json emitter;
            emitter["id"] = "emitter-a";
            emitter["type"] = "fan";
            emitter["startTick"] = 0;
            emitter["duration"] = 120;
            emitter["interval"] = 6;
            emitter["count"] = 12;
            emitter["angle"] = 90.0;
            emitter["spread"] = 120.0;
            emitter["speed"] = 2.6;
            emitter["speedJitter"] = 0.0;
            emitter["angleJitter"] = 0.0;
            emitter["accel"] = 0.0;
            emitter["maxSpeed"] = 0.0;
            emitter["angularVelocity"] = 0.0;
            emitter["aim"] = "none";
            emitter["spinPerWave"] = 6.0;
            emitter["origin"] = ordered_json::array({0.0, 0.0});
            emitter["bullet"] = bullet;
            pattern["emitters"] = ordered_json::array({emitter});
            return pattern;
        }

        ordered_json makeStage(const ScaffoldOptions &options)
        {
            ordered_json stage;
            stage["formatVersion"] = 1;
            stage["id"] = options.stageId;
            stage["name"] = "First Stage";
            stage["background"] = options.backgroundId;
            stage["length"] = 1800;
            stage["playerSpawn"] = ordered_json::array({480, 640});

            ordered_json dialogueEvent;
            dialogueEvent["tick"] = 60;
            dialogueEvent["type"] = "dialogue";
            dialogueEvent["dialogue"] = options.dialogueId;

            ordered_json wave;
            wave["sprite"] = "enemy_fairy";
            wave["pattern"] = options.patternId;
            wave["count"] = 5;
            wave["spawnInterval"] = 24;
            wave["hp"] = 30;
            wave["path"] = "left_to_right";
            wave["start"] = ordered_json::array({80, 160});
            wave["dropItem"] = "point";

            ordered_json waveEvent;
            waveEvent["tick"] = 120;
            waveEvent["type"] = "wave";
            waveEvent["wave"] = wave;

            ordered_json clearEvent;
            clearEvent["tick"] = 1700;
            clearEvent["type"] = "clear";

            stage["events"] = ordered_json::array({dialogueEvent, waveEvent, clearEvent});
            return stage;
        }

        std::string makeContentReadme(const ScaffoldOptions &options, const std::string &gameId)
        {
            const std::string slug = slugify(options.name);
            std::string readme;
            readme += "# " + options.name + "\n\n";
            readme += "A minimal standalone Vulkan STG content project generated by\n";
            readme += "`vstg init` (project id `" + gameId + "`).  It contains one character, one\n";
            readme += "background, one dialogue, one danmaku pattern and one stage, and it follows\n";
            readme += "the Vulkan STG asset formats (`formatVersion: 1`).\n\n";
            readme += "## Layout\n\n";
            readme += "```\n";
            readme += "game.json\n";
            readme += "characters/" + options.characterId + ".json\n";
            readme += "backgrounds/" + options.backgroundId + ".json\n";
            readme += "dialogue/" + options.dialogueId + ".json\n";
            readme += "danmaku/" + options.patternId + ".json\n";
            readme += "stages/" + options.stageId + ".json\n";
            readme += "textures/README.md\n";
            readme += "```\n\n";
            readme += "## Validate and pack\n\n";
            readme += "```sh\n";
            readme += "# Validate schema, ids and cross-file references\n";
            readme += "vstg validate .\n\n";
            readme += "# Build a deterministic .vstgpack (docs and the build dir are excluded)\n";
            readme += "vstg pack . -o build/" + (slug.empty() ? std::string("content") : slug) +
                    ".vstgpack --exclude \"*.md\" --exclude \"build/**\"\n\n";
            readme += "# Inspect, verify or unpack the pack\n";
            readme += "vstg list build/" + (slug.empty() ? std::string("content") : slug) + ".vstgpack\n";
            readme += "vstg verify build/" + (slug.empty() ? std::string("content") : slug) + ".vstgpack\n";
            readme += "vstg unpack build/" + (slug.empty() ? std::string("content") : slug) +
                    ".vstgpack -o elsewhere/\n";
            readme += "```\n\n";
            readme += "## Textures\n\n";
            readme += "Add texture files under `textures/`; a texture is named by its file stem, so\n";
            readme += "`textures/player_ship.png` provides the texture name `player_ship`.  Art is\n";
            readme += "optional while iterating on gameplay: `vstg validate` skips texture checks\n";
            readme += "until at least one image exists.\n";
            return readme;
        }

        std::string makeTexturesReadme()
        {
            return "# Textures\n\n"
                    "Place PNG (or JPEG/BMP/TGA/KTX/DDS) textures here.  A runtime texture name is\n"
                    "the file stem, so `player_ship.png` becomes the texture name `player_ship`.\n\n"
                    "The scaffold references these texture names from its JSON documents:\n\n"
                    "* `player_ship`, `player_ship_focus`, `bullet_player` (character)\n"
                    "* `bg_stars` (background layer)\n"
                    "* `portrait_player` (dialogue portrait)\n"
                    "* `bullet_orb_red` (danmaku bullet)\n"
                    "* `enemy_fairy` (stage wave enemy)\n\n"
                    "No binary art is generated by `vstg init`.\n";
        }
    } // namespace

    ScaffoldResult ProjectScaffold::create(const std::filesystem::path &directory,
                                           const ScaffoldOptions &options)
    {
        if (trimAscii(options.name).empty()) { fail(ErrorKind::Usage, "project name must not be empty"); }
        if (directory.empty()) { fail(ErrorKind::Usage, "project directory must not be empty"); }
        validatePositive(options.logicalWidth, "logicalWidth");
        validatePositive(options.logicalHeight, "logicalHeight");
        validatePositive(options.tickRate, "tickRate");

        std::string gameId = options.gameId.empty() ? slugify(options.name) : options.gameId;
        if (gameId.empty()) { gameId = "vstg_game"; }
        validateId(gameId, "game id");
        validateId(options.characterId, "character id");
        validateId(options.backgroundId, "background id");
        validateId(options.dialogueId, "dialogue id");
        validateId(options.patternId, "pattern id");
        validateId(options.stageId, "stage id");

        std::error_code error;
        const bool exists = std::filesystem::exists(directory, error);
        if (error) { fail(ErrorKind::Io, "cannot inspect \"" + toGenericString(directory) + "\": " + error.message()); }
        if (exists)
        {
            if (!std::filesystem::is_directory(directory, error))
            {
                fail(ErrorKind::Io, "target exists and is not a directory: " + toGenericString(directory));
            }
            bool nonEmpty = false;
            std::filesystem::directory_iterator iterator(directory, error);
            if (error)
            {
                fail(ErrorKind::Io, "cannot read target directory \"" + toGenericString(directory) + "\": " +
                                    error.message());
            }
            const std::filesystem::directory_iterator end;
            if (iterator != end) { nonEmpty = true; }
            if (nonEmpty && !options.force)
            {
                fail(ErrorKind::Usage, "target directory \"" + toGenericString(directory) +
                                       "\" is not empty; pass --force to write the scaffold anyway");
            }
        } else
        {
            std::filesystem::create_directories(directory, error);
            if (error)
            {
                fail(ErrorKind::Io, "cannot create directory \"" + toGenericString(directory) + "\": " +
                                    error.message());
            }
        }

        std::vector<ScaffoldFile> files;
        files.push_back({"game.json", dumpJson(makeGame(options, gameId))});
        files.push_back({"characters/" + options.characterId + ".json", dumpJson(makeCharacter(options))});
        files.push_back({"backgrounds/" + options.backgroundId + ".json", dumpJson(makeBackground(options))});
        files.push_back({"dialogue/" + options.dialogueId + ".json", dumpJson(makeDialogue(options))});
        files.push_back({"danmaku/" + options.patternId + ".json", dumpJson(makePattern(options))});
        files.push_back({"stages/" + options.stageId + ".json", dumpJson(makeStage(options))});
        files.push_back({"textures/README.md", makeTexturesReadme()});
        files.push_back({"README.md", makeContentReadme(options, gameId)});

        ScaffoldResult result;
        result.directory = directory;
        result.gameId = gameId;
        result.files.reserve(files.size());
        for (const ScaffoldFile &file: files)
        {
            const std::filesystem::path target = directory / std::filesystem::path(file.relativePath);
            writeTextFile(target, file.contents);
            result.files.push_back(target);
        }
        return result;
    }

    ScaffoldResult ProjectScaffold::create(const std::filesystem::path &directory,
                                           const std::string &name,
                                           bool force)
    {
        ScaffoldOptions options;
        options.name = name;
        options.force = force;
        return create(directory, options);
    }
} // namespace vstg::toolchains
