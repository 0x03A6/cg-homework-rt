#version 430 core

struct Material {
    vec3 albedo;    // 漫反射颜色
    float metallic; // 金属度
    float roughness; // 粗糙度
};

uniform Material material;
uniform mat4 view_inv;
uniform int power;
uniform int maxIter;
uniform float aspectRatio;
uniform int fractalId; // 0: Mandelbulb, 1: Mandelbox, 2: Menger Sponge
uniform float normalEpsilon;
uniform float maxSightDistance;
uniform float hitSurfaceEpsilon;

in vec2 pos;
out vec4 fragColor;

float sdMandelbulb(vec3 p) {
    vec3 z = vec3(0.0);
    float dr = 1.0;
    float r = 0.0;
    for(int i = 0; i < maxIter; i++) {
        r = length(z);
        if(r > 2.0) break;
        
        // 转换到球坐标系
        float theta = atan(sqrt(z.x*z.x + z.y*z.y), z.z);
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

void sphereFold(inout vec3 z, inout float dz) {
	float r2 = dot(z,z);
    const float minRadius2 = 0.25;
    const float fixedRadius2 = 1.0;
	if (r2<minRadius2) { 
		// linear inner scaling
		float temp = (fixedRadius2/minRadius2);
		z *= temp;
		dz*= temp;
	} else if (r2<fixedRadius2) { 
		// this is the actual sphere inversion
		float temp =(fixedRadius2/r2);
		z *= temp;
		dz*= temp;
	}
}

void boxFold(inout vec3 z, inout float dz) {
    const float foldingLimit = 1.0;
	z = clamp(z, -foldingLimit, foldingLimit) * 2.0 - z;
}

float sdMandelbox(vec3 z)
{
	vec3 offset = z;
	float dr = 1.0;
    const float Scale = -2.0;
	for (int n = 0; n < maxIter; n++) {
		boxFold(z,dr);       // Reflect
		sphereFold(z,dr);    // Sphere Inversion
 		
                z=Scale*z + offset;  // Scale & Translate
                dr = dr*abs(Scale)+1.0;
	}
	float r = length(z);
	return r/abs(dr);
}

// --- MANDELBOX END ---

// --- MENGER SPONGE ---

float sdBox(vec3 p) {
    vec3 q = abs(p) - 1.5;
    return length(max(q, 0.0)) + min(max(q.x, max(q.y, q.z)), 0.0);
}

float sdSponge(vec3 p){
    float size = 1.0;
    for (int iter = 0; iter < maxIter; iter++) {
        p = abs(p);
        if (p.y > p.x) p.xy = p.yx;
	if (p.z > p.y) p.yz = p.zy;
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

float sdf(vec3 p) {
    switch (fractalId) {
        case 0:  return sdMandelbulb(p);
        case 1:  return sdMandelbox(p);
        case 2:  return sdSponge(p);
    }
}

// ray marching
float march(const vec3 ro, const vec3 rd) {
    float t = 0.0;
    for (;;) {
        const vec3 p = ro + t * rd;
        const float delta_t = sdf(p);
        t += delta_t;
        if (delta_t < hitSurfaceEpsilon || t > maxSightDistance) {
            break;
        }
    }
    return t;
}

vec3 getNormal(const vec3 p) {

    const float eps = normalEpsilon;
    
    const vec3 n = vec3(
        sdf(p + vec3(eps, 0.0, 0.0)) - 
        sdf(p - vec3(eps, 0.0, 0.0)),
        
        sdf(p + vec3(0.0, eps, 0.0)) - 
        sdf(p - vec3(0.0, eps, 0.0)),
        
        sdf(p + vec3(0.0, 0.0, eps)) - 
        sdf(p - vec3(0.0, 0.0, eps))
    );
    
    return normalize(n); // 单位化法向量
}

void main() {
	
    vec2 uv = pos.xy;
    uv.x *= aspectRatio;
    vec3 rd_camera = normalize(vec3(uv, -1.0));

    vec3 ro_world = vec3(view_inv[3]);
    vec3 rd_world = normalize(mat3(view_inv) * rd_camera);

    const float t = march(ro_world, rd_world);
    if (t <= maxSightDistance) {
        const vec3 n = getNormal(ro_world + t * rd_world);
        fragColor = vec4((n + vec3(1.0)) * 0.5, 1.0);
    } else {
        fragColor = vec4(vec3(0.8), 1.0);
    }
}

//