#version 330 core
in vec2 texCoords;
out vec4 FragColor;

uniform sampler2D glyph;
uniform vec3 color;

void main() {
    vec4 sample = vec4(1.0, 1.0, 1.0, texture(glyph, texCoords).r);
    FragColor = vec4(color, 1.0) * sample;
}
