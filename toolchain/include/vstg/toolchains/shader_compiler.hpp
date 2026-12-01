#ifndef VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_SHADER_COMPILER_HPP_
#define VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_SHADER_COMPILER_HPP_

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

#include "vstg/toolchains/export.hpp"

namespace vstg::toolchains
{
    /// GLSL shader stage, derived from the file extension.
    enum class ShaderStage
    {
        Vertex,
        Fragment,
        Compute,
        Unknown,
    };

    /// "vert"/"frag"/"comp", or "" for ShaderStage::Unknown.
    [[nodiscard]] VSTG_TOOLCHAINS_API const char *shaderStageName(ShaderStage stage) noexcept;

    /// Map a shader source path's extension onto a stage: .vert -> Vertex,
/// .frag -> Fragment, .comp -> Compute (case-insensitive), anything else
/// Unknown.
    [[nodiscard]] VSTG_TOOLCHAINS_API ShaderStage shaderStageFromPath(const std::filesystem::path &sourcePath);

    /// Output options for ShaderCompiler::compile().
    struct ShaderCompileOptions
    {
        /// Where to write the compiled SPIR-V module.  May be empty when
    /// embedHeaderPath is set (the .spv then only exists transiently).
        std::filesystem::path outputPath;

        /// Optional path of a generated C++ header with the SPIR-V byte array.
        std::filesystem::path embedHeaderPath;

        /// Base C++ identifier for the embedded array (defaults to the sanitized
    /// source file stem).  Sanitized with sanitizeIdentifier().
        std::string embedName;

        /// Extra arguments passed through to the shader compiler.
        std::vector<std::string> extraArguments;
    };

    /// Result of a successful shader compilation.
    struct ShaderCompileResult
    {
        std::vector<std::uint8_t> spirv; ///< Compiled SPIR-V bytes.
        std::filesystem::path spirvPath; ///< Written .spv path, empty if not requested.
        std::filesystem::path headerPath; ///< Generated header path, empty if not requested.
        std::string embeddedIdentifier; ///< Sanitized C++ array identifier.
        std::filesystem::path compilerExecutable; ///< Compiler that was used.
        std::string compilerName; ///< "glslc" or "glslangValidator".
    };

    /// Compiles GLSL to SPIR-V by invoking a Vulkan shader compiler installed on
/// the system.
///
/// The compiler is discovered from, in order: the VSTG_SHADER_COMPILER
/// environment variable (explicit executable path), PATH (`glslc`, then
/// `glslangValidator`), and `$VULKAN_SDK/bin`.  No external process library is
/// used: POSIX uses fork/exec with an explicit argument vector, Windows uses
/// CreateProcess with fully quoted arguments, so paths containing spaces are
/// safe.
///
/// When no compiler is installed, compile() throws ErrorKind::ExternalTool with
/// install guidance.  Compiler failures throw ErrorKind::Process and include
/// the compiler's diagnostic output.
    class VSTG_TOOLCHAINS_API ShaderCompiler
    {
    public:
        ShaderCompiler() = default;

        /// Use a specific compiler executable (useful for tests and wrappers).
        explicit ShaderCompiler(std::filesystem::path executablePath);

        /// Search for an installed compiler.  available() is false when none is
    /// found; compile() then explains what to install.
        [[nodiscard]] static ShaderCompiler detect();

        /// Path of the first compiler found using the documented search order.
    /// Returns an empty path when none is installed.
        [[nodiscard]] static std::filesystem::path locateExecutable();

        [[nodiscard]] bool available() const noexcept { return !executable_.empty(); }
        [[nodiscard]] const std::filesystem::path &executablePath() const noexcept { return executable_; }

        [[nodiscard]] std::string compilerName() const;

        /// Compile one GLSL file to SPIR-V, optionally writing a .spv file and/or a
    /// generated embeddable C++ header.
        [[nodiscard]] ShaderCompileResult compile(const std::filesystem::path &glslPath,
                                                  const ShaderCompileOptions &options) const;

    private:
        std::filesystem::path executable_;
    };
} // namespace vstg::toolchains

#endif  // VSTG_TOOLCHAINS_INCLUDE_VSTG_TOOLCHAINS_SHADER_COMPILER_HPP_
