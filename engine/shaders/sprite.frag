#version 450
// VSTG 2D sprite batch fragment shader.
// Every draw binds one combined image sampler; solid colours use the built-in
// 1x1 white texture, circles use the built-in anti-aliased circle texture.

layout(location = 0) in vec2 vUv;
layout(location = 1) in vec4 vColor;

layout(set = 1, binding = 0) uniform sampler2D uTexture;

layout(location = 0) out vec4 outColor;

void main() {
    outColor = texture(uTexture, vUv) * vColor;
}
