#version 430 core

in vec2 pos;  // 从[-1, 1]范围
out vec4 fragColor;

uniform sampler2D accumulationTexture;
uniform int frameCount;

void main() {
    // 将坐标从[-1, 1]转换到[0, 1]纹理坐标
    vec2 texCoord = pos * 0.5 + 0.5;
    
    // 读取累积颜色
    vec4 accum = texture(accumulationTexture, texCoord);
    vec3 color = accum.rgb;
    
    // 除以帧数得到平均值
    if (frameCount > 0) {
        color /= float(frameCount);
    }
    
    fragColor = vec4(color, 1.0);
}

// 