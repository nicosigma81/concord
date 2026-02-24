#version 330 core
in vec2 texCoords;
out vec4 FragColor;

uniform sampler2D glyph;
uniform vec3 color;

void main() {
    FragColor = vec4(color, texture(glyph, texCoords).r);
}
