#pragma once

#include <glm/glm.hpp>

#include "ShaderProgram.h"

using namespace glm;


inline float sdMandelbulb(vec3 p, int maxIterations) {
    vec3 z = vec3(0.0);
    float dr = 1.0;
    float r = 0.0;
	const float power = 8.0;
    for (int i = 0; i < maxIterations; i++) {
        r = length(z);
        if (r > 2.0) break;

        // 转换到球坐标系
        float theta = atan(sqrt(z.x * z.x + z.y * z.y), z.z);
        float phi = atan(z.y, z.x);

        // 应用幂运算
        float powerFactor = pow(r, power - 1.0);
        theta = theta * power;
        phi = phi * power;

        // 转换回笛卡尔坐标系
        z = vec3(
            powerFactor * sin(theta) * cos(phi),
            powerFactor * sin(theta) * sin(phi),
            powerFactor * cos(theta)
        );

        // 添加常量
        z += p;

        // 更新导数
        dr = dr * pow(r, power - 1.0) * power + 1.0;
    }

    return 0.5 * log(r) * r / dr;
}

// --- MANDELBOX ---

inline void sphereFold(vec3 &z, float &dz) {
    float r2 = dot(z, z);
    const float minRadius2 = 0.25;
    const float fixedRadius2 = 1.0;
    if (r2 < minRadius2) {
        // linear inner scaling
        float temp = (fixedRadius2 / minRadius2);
        z *= temp;
        dz *= temp;
    }
    else if (r2 < fixedRadius2) {
        // this is the actual sphere inversion
        float temp = (fixedRadius2 / r2);
        z *= temp;
        dz *= temp;
    }
}

inline void boxFold(vec3 &z, float &dz) {
    const float foldingLimit = 1.0;
    z = clamp(z, -foldingLimit, foldingLimit) * 2.0f - z;
}

inline float sdMandelbox(vec3 z, const int maxIter)
{
    vec3 offset = z;
    float dr = 1.0;
    const float Scale = -2.0;
    for (int n = 0; n < maxIter; n++) {
        boxFold(z, dr);       // Reflect
        sphereFold(z, dr);    // Sphere Inversion

        z = Scale * z + offset;  // Scale & Translate
        dr = dr * abs(Scale) + 1.0;
    }
    float r = length(z);
    return r / abs(dr);
}

// --- MANDELBOX END ---

// --- MENGER SPONGE ---

inline float sdBox(vec3 p) {
    vec3 q = abs(p) - 1.5f;
    return length(max(q, 0.0f)) + min(max(q.x, max(q.y, q.z)), 0.0f);
}

inline float sdSponge(vec3 p, const int maxIter) {
    float size = 1.0;
    for (int iter = 0; iter < maxIter; iter++) {
        p = abs(p);
        if (p.y > p.x) std::swap(p.x, p.y);
        if (p.z > p.y) std::swap(p.y, p.z);
        if (p.z > 0.5)
            p -= vec3(1.0, 1.0, 1.0);
        else
            p -= vec3(1.0, 1.0, 0.0);
        p *= 3.0;
        size /= 3.0;
    }
    return sdBox(p) * size;
}

// --- MENGER SPONGE END ---

struct Material {
    glm::vec3 albedo;    // 漫反射颜色
    float metallic;      // 金属度
    float roughness;     // 粗糙度
};

enum FractalType {
	Mandelbulb = 0,
	Mandelbox = 1,
	MengerSponge = 2
};

struct RenderingInfo {
    int power;
    int maxIter;
    Material material;
    float aspectRatio;
    int fractalId;
	float normalEpsilon;    // epsilon used to compute normal vector
    float maxSightDistance;
    float hitSurfaceEpsilon;

    GLint powerLoc;
    GLint maxIterLoc;
    GLint albedoLoc;
    GLint metallicLoc;
    GLint roughnessLoc;
    GLint aspectRatioLoc;
	GLint fractalIdLoc;
	GLint normalEpsilonLoc;
	GLint maxSightDistanceLoc;
	GLint hitSurfaceEpsilonLoc;

    inline RenderingInfo(// const GLuint program,
        const int _power, const int _maxIter, const Material _material,
        const float _aspect_ratio, const int _fractalId, const float _normalEpsilon,
        const float _maxSightDistance, const float _hitSurfaceEpsilon)
        : power(_power), maxIter(_maxIter), material(_material),
          aspectRatio(_aspect_ratio), fractalId(_fractalId), normalEpsilon(_normalEpsilon),
          maxSightDistance(_maxSightDistance), hitSurfaceEpsilon(_hitSurfaceEpsilon) {

  //      powerLoc = glGetUniformLocation(program, "power");
  //      maxIterLoc = glGetUniformLocation(program, "maxIter");
  //      albedoLoc = glGetUniformLocation(program, "material.albedo");
  //      metallicLoc = glGetUniformLocation(program, "material.metallic");
  //      roughnessLoc = glGetUniformLocation(program, "material.roughness");
  //      aspectRatioLoc = glGetUniformLocation(program, "aspectRatio");
		//fractalIdLoc = glGetUniformLocation(program, "fractalId");
		//normalEpsilonLoc = glGetUniformLocation(program, "normalEpsilon");
		//maxSightDistanceLoc = glGetUniformLocation(program, "maxSightDistance");
		//hitSurfaceEpsilonLoc = glGetUniformLocation(program, "hitSurfaceEpsilon");
    }

    inline void getLocations(const GLuint program) {
        powerLoc = glGetUniformLocation(program, "power");
        maxIterLoc = glGetUniformLocation(program, "maxIter");
        albedoLoc = glGetUniformLocation(program, "material.albedo");
        metallicLoc = glGetUniformLocation(program, "material.metallic");
        roughnessLoc = glGetUniformLocation(program, "material.roughness");
        aspectRatioLoc = glGetUniformLocation(program, "aspectRatio");
        fractalIdLoc = glGetUniformLocation(program, "fractalId");
        normalEpsilonLoc = glGetUniformLocation(program, "normalEpsilon");
        maxSightDistanceLoc = glGetUniformLocation(program, "maxSightDistance");
        hitSurfaceEpsilonLoc = glGetUniformLocation(program, "hitSurfaceEpsilon");
    }

    inline void sendInfo() const {
        glUniform1i(powerLoc, power);
        glUniform1i(maxIterLoc, maxIter);
        glUniform3f(albedoLoc, material.albedo.r, material.albedo.g, material.albedo.b);
        glUniform1f(metallicLoc, material.metallic);
        glUniform1f(roughnessLoc, material.roughness);
        glUniform1f(aspectRatioLoc, aspectRatio);
		glUniform1i(fractalIdLoc, fractalId);
		glUniform1f(normalEpsilonLoc, normalEpsilon);
		glUniform1f(maxSightDistanceLoc, maxSightDistance);
		glUniform1f(hitSurfaceEpsilonLoc, hitSurfaceEpsilon);
    }
};

inline float sdf(const int fractalId, vec3 p, const RenderingInfo& info) {
    switch (fractalId) {
    case 0:  return sdMandelbulb(p, info.power);
    case 1:  return sdMandelbox(p, info.power);
    case 2:  return sdSponge(p, info.maxIter);
    }
}