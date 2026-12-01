#include <cstdint>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "test_harness.hpp"
#include "test_util.hpp"
#include "vstg/toolchains/error.hpp"
#include "vstg/toolchains/file_util.hpp"
#include "vstg/toolchains/shader_compiler.hpp"

using namespace vstg::toolchains;
using namespace vstg::test;

VSTG_TEST (shaderStageDetection)
{
    CHECK_EQ(static_cast<int>(shaderStageFromPath("shader.vert")), static_cast<int>(ShaderStage::Vertex));
    CHECK_EQ(static_cast<int>(shaderStageFromPath("shader.frag")), static_cast<int>(ShaderStage::Fragment));
    CHECK_EQ(static_cast<int>(shaderStageFromPath("shader.comp")), static_cast<int>(ShaderStage::Compute));
    CHECK_EQ(static_cast<int>(shaderStageFromPath("shader.FRAG")), static_cast<int>(ShaderStage::Fragment));
    CHECK_EQ(static_cast<int>(shaderStageFromPath("shader.glsl")), static_cast<int>(ShaderStage::Unknown));
    CHECK_EQ(std::string(shaderStageName(ShaderStage::Vertex)), std::string("vert"));
    CHECK_EQ(std::string(shaderStageName(ShaderStage::Fragment)), std::string("frag"));
    CHECK_EQ(std::string(shaderStageName(ShaderStage::Compute)), std::string("comp"));
}

VSTG_TEST (shaderCompilesToSpirvAndEmbedsHeader)
{
    const ShaderCompiler compiler = ShaderCompiler::detect();
    if (!compiler.available())
    {
        std::cout << "  SKIP: no glslc/glslangValidator found (set PATH, VULKAN_SDK or "
                "VSTG_SHADER_COMPILER to enable this test)\n";
        return;
    }
    std::cout << "  using shader compiler: " << compiler.executablePath() << " (" << compiler.compilerName()
            << ")\n";
    TempDir temp;

    ShaderCompileOptions compileOptions;
    compileOptions.outputPath = temp.file("triangle.vert.spv");
    const ShaderCompileResult compiled = compiler.compile(fixturePath("shaders/triangle.vert"), compileOptions);
    CHECK_TRUE(compiled.spirv.size() > 20);
    CHECK_EQ(compiled.spirv.size() % 4, std::size_t(0));
    CHECK_EQ(static_cast<unsigned>(compiled.spirv[0]), 0x03u);
    CHECK_EQ(static_cast<unsigned>(compiled.spirv[1]), 0x02u);
    CHECK_EQ(static_cast<unsigned>(compiled.spirv[2]), 0x23u);
    CHECK_EQ(static_cast<unsigned>(compiled.spirv[3]), 0x07u);
    CHECK_TRUE(readFileBytes(temp.file("triangle.vert.spv")) == compiled.spirv);
    CHECK_TRUE(compiled.headerPath.empty());

    ShaderCompileOptions embedOptions;
    embedOptions.embedHeaderPath = temp.file("triangle_vert.hpp");
    embedOptions.embedName = "triangle_vert";
    const ShaderCompileResult embedded = compiler.compile(fixturePath("shaders/triangle.vert"), embedOptions);
    CHECK_TRUE(embedded.spirvPath.empty());
    CHECK_EQ(embedded.embeddedIdentifier, std::string("triangle_vert"));
    const std::string header = readTextFile(temp.file("triangle_vert.hpp"));
    CHECK_TRUE(header.find("#pragma once") != std::string::npos);
    CHECK_TRUE(header.find("inline constexpr unsigned char triangle_vert[]") != std::string::npos);
    CHECK_TRUE(header.find("inline constexpr std::size_t triangle_vertSize = sizeof(triangle_vert);") !=
               std::string::npos);
    CHECK_TRUE(header.find("0x03, 0x02, 0x23, 0x07") != std::string::npos);

    // Default identifier comes from the shader file stem.
    ShaderCompileOptions autoName;
    autoName.embedHeaderPath = temp.file("auto.hpp");
    const ShaderCompileResult autoNamed = compiler.compile(fixturePath("shaders/triangle.vert"), autoName);
    CHECK_EQ(autoNamed.embeddedIdentifier, std::string("triangle"));
    CHECK_TRUE(readTextFile(temp.file("auto.hpp")).find("unsigned char triangle[]") != std::string::npos);
}

VSTG_TEST (shaderCompilerFailuresAreReported)
{
    const ShaderCompiler compiler = ShaderCompiler::detect();
    if (!compiler.available())
    {
        std::cout << "  SKIP: no shader compiler available for failure-path test\n";
        return;
    }
    TempDir temp;
    ShaderCompileOptions options;
    options.outputPath = temp.file("broken.vert.spv");
    bool threw = false;
    try
    {
        const ShaderCompileResult result = compiler.compile(fixturePath("shaders/broken.vert"), options);
        (void) result;
    } catch (const Error &error)
    {
        threw = true;
        CHECK_EQ(static_cast<int>(error.kind()), static_cast<int>(ErrorKind::Process));
    }
    CHECK_TRUE(threw);
    CHECK_FALSE(std::filesystem::exists(temp.file("broken.vert.spv")));
}

VSTG_TEST (shaderUsageErrors)
{
    const ShaderCompiler compiler = ShaderCompiler::detect();
    if (!compiler.available())
    {
        std::cout << "  SKIP: no shader compiler available for usage-error test\n";
        return;
    }
    TempDir temp;
    ShaderCompileOptions noOutput;
    bool threw = false;
    try
    {
        const ShaderCompileResult result = compiler.compile(fixturePath("shaders/triangle.vert"), noOutput);
        (void) result;
    } catch (const Error &error)
    {
        threw = true;
        CHECK_EQ(static_cast<int>(error.kind()), static_cast<int>(ErrorKind::Usage));
    }
    CHECK_TRUE(threw);
}
