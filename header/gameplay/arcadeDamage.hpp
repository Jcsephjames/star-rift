#pragma once

// Stable model-space breaches for the in-flight hull material.
// RGB is the exposed machinery. Alpha is coverage over the pilot's actual paint.
namespace arcadeDamage {
inline constexpr char layer[] = R"glsl(
float breach(vec2 hull, vec2 centre, vec2 radius) {
    vec2 p = abs((hull-centre)/radius);
    return max(max(p.x,p.y),0.69*(p.x+p.y));
}
vec4 hullDamage(vec2 hull, float health, float pulse) {
    // Missing plates reveal recessed ribs, pipes and hot conduits in hull
    // coordinates. The same sections stay exposed through turns and rolls.
    if (health < 0.74) {
        float damage = 0.74-health;
        float d = min(breach(hull,vec2(0.35,0.60),vec2(0.105,0.15))-min(1.0,damage*3.4),
                      breach(hull,vec2(0.64,0.45),vec2(0.10,0.13))-clamp((damage-0.21)*4.0,0.0,1.0));
        d = min(d,breach(hull,vec2(0.5,0.73),vec2(0.085,0.13))-clamp((damage-0.4)*3.0,0.0,1.0));
        if (d<0.2) {
            float ribs = smoothstep(0.16,0.47,abs(fract(hull.y*17.0)-0.5));
            float pipe = 1.0-smoothstep(0.08,0.2,abs(fract(hull.x*13.0)-0.5));
            vec3 inside = vec3(0.045,0.052,0.068)+ribs*vec3(0.26,0.32,0.35);
            inside += pipe*vec3(1.0,0.31,0.05)*(0.79+0.18*pulse);
            inside += vec3(0.52,0.19,0.04)*smoothstep(-0.21,0.0,d);
            return vec4(inside,1.0-smoothstep(-0.07,0.19,d));
        }
    }
    return vec4(0.0);
}
)glsl";
}
