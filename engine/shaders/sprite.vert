#version 450
// VSTG 2D sprite batch vertex shader.
// Vertices arrive in logical playfield pixels (origin top-left, +Y down).
// FrameUBO::projection maps that space into clip space with letterboxing.

layout(location = 0) in vec2 inPosition;
layout(location = 1) in vec2 inUv;
layout(location = 2) in vec4 inColor;

layout(set = 0, binding = 0) uniform FrameUniform {
    mat4 projection;
} frame;

layout(location = 0) out vec2 vUv;
layout(location = 1) out vec4 vColor;

void main() {
    gl_Position = frame.projection * vec4(inPosition, 0.0, 1.0);
    vUv = inUv;
    vColor = inColor;
}
