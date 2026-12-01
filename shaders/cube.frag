#version 450

layout(location = 0) in vec3 fragPos;
layout(location = 1) in vec3 fragNormal;
layout(location = 2) in vec3 fragColor;
layout(location = 3) in vec2 fragUV;

layout(location = 0) out vec4 outColor;

layout(set = 0, binding = 0) uniform SceneUBO {
    mat4 view;
    mat4 proj;
    vec4 cameraPos;
    vec4 lightDir;
    vec4 lightColor;
    vec4 ambientColor;
    mat4 lightViewProj;
} scene;

struct PointLight {
    vec4 position;
    vec4 color;
};
layout(set = 0, binding = 1) readonly buffer PointLights {
    PointLight lights[];
} point_lights;

struct SpotLight {
    vec4 position;
    vec4 direction;
    vec4 color;
    vec4 params;
};
layout(set = 0, binding = 2) readonly buffer SpotLights {
    SpotLight spotLights[];
} spot_lights;

layout(set = 1, binding = 0) uniform ModelUBO {
    mat4 model;
    vec4 albedo;
    vec4 specularColor;
} model_ubo;

layout(set = 2, binding = 0) uniform sampler2D albedoSampler;
layout(set = 3, binding = 0) uniform sampler2DShadow shadowMap;

// Keep this layout identical to the 24-byte C++ PushConstants structure.
layout(push_constant) uniform PushConstants {
    float time;
    uint useTricky;
    uint pointLightCount;
    uint spotLightCount;
    uint showShadowMask;
    uint shadowTestMode;
} pc;

const float LENGTH_EPSILON_SQUARED = 1e-10;
const float MIN_LIGHT_DISTANCE_SQUARED = 1e-4;

vec3 safeDirection(vec3 value) {
    float lengthSquared = dot(value, value);
    if (lengthSquared <= LENGTH_EPSILON_SQUARED) {
        return vec3(0.0);
    }
    return value * inversesqrt(lengthSquared);
}

float blinnPhongSpecular(vec3 N, vec3 L, vec3 V, float shininess) {
    // A light behind the surface cannot create a front-side highlight.
    if (dot(N, L) <= 0.0 || dot(V, V) <= LENGTH_EPSILON_SQUARED) {
        return 0.0;
    }
    vec3 halfVector = L + V;
    float lengthSquared = dot(halfVector, halfVector);
    if (lengthSquared <= LENGTH_EPSILON_SQUARED) {
        return 0.0;
    }
    vec3 H = halfVector * inversesqrt(lengthSquared);
    return pow(max(dot(N, H), 0.0), max(shininess, 1.0));
}

float directionalVisibility() {
    vec4 lightSpacePos = scene.lightViewProj * vec4(fragPos, 1.0);
    if (lightSpacePos.w <= 1e-6) {
        return 1.0;
    }

    vec3 projCoords = lightSpacePos.xyz / lightSpacePos.w;
    // The light projection already contains the Vulkan Y correction.
    // The positive-height shadow viewport uses this same XY mapping.
    projCoords.xy = projCoords.xy * 0.5 + 0.5;

    if (projCoords.x < 0.0 || projCoords.x > 1.0 ||
        projCoords.y < 0.0 || projCoords.y > 1.0 ||
        projCoords.z < 0.0 || projCoords.z > 1.0) {
        return 1.0;
    }

    // Depth bias is applied while rendering the shadow map, not twice.
    return texture(shadowMap, vec3(projCoords.xy, projCoords.z));
}

void main() {
    float shadow = directionalVisibility();
    if (pc.showShadowMask != 0u) {
        // White: visible to the directional light. Black: occluded.
        outColor = vec4(vec3(shadow), 1.0);
        return;
    }

    bool testMode = pc.shadowTestMode != 0u;
    vec3 N = safeDirection(fragNormal);
    vec3 V = safeDirection(scene.cameraPos.xyz - fragPos);
    if (dot(N, V) < 0.0) {
        N = -N;
    }

    vec3 albedo;
    if (testMode) {
        // Neutral surfaces make the directional shadow easy to inspect.
        albedo = vec3(0.7);
    } else {
        if (pc.useTricky != 0u) {
            vec2 uv1 = fragUV + vec2(sin(pc.time) * 0.15, cos(pc.time) * 0.15);
            vec2 uv2 = fragUV * 2.0 + vec2(pc.time * 0.1, -pc.time * 0.1);
            vec2 uv3 = fragUV * 3.0 + vec2(-pc.time * 0.05, pc.time * 0.07);

            vec3 s1 = texture(albedoSampler, uv1).rgb;
            vec3 s2 = texture(albedoSampler, uv2).rgb;
            vec3 s3 = texture(albedoSampler, uv3).rgb;
            vec3 modulation = vec3(
                0.5 + 0.5 * sin(pc.time * 2.0 + fragUV.x * 10.0),
                0.5 + 0.5 * sin(pc.time * 2.3 + fragUV.y * 10.0),
                0.5 + 0.5 * sin(pc.time * 1.7 + (fragUV.x + fragUV.y) * 8.0)
            );
            albedo = (s1 + s2 + s3) / 3.0 * modulation;
        } else {
            albedo = texture(albedoSampler, fragUV).rgb;
        }
        albedo *= model_ubo.albedo.rgb;
    }

    float shininess = max(model_ubo.albedo.w, 1.0);
    vec3 materialSpecular = model_ubo.specularColor.rgb;
    vec3 L = safeDirection(-scene.lightDir.xyz);
    vec3 ambient = scene.ambientColor.rgb * albedo;
    float diff = max(dot(N, L), 0.0);
    vec3 radiance = scene.lightColor.rgb * max(scene.lightColor.w, 0.0);
    vec3 diffuse = diff * radiance * albedo;
    vec3 specular = vec3(0.0);
    if (!testMode) {
        specular = blinnPhongSpecular(N, L, V, shininess) * radiance * materialSpecular;
    }
    vec3 result = ambient + (diffuse + specular) * shadow;

    if (testMode) {
        outColor = vec4(result, 1.0);
        return;
    }

    // Only the directional light has a shadow map in this implementation.
    uint pointCount = min(pc.pointLightCount, uint(point_lights.lights.length()));
    for (uint i = 0u; i < pointCount; ++i) {
        float intensity = point_lights.lights[i].color.w;
        if (intensity <= 0.0) {
            continue;
        }

        vec3 toLight = point_lights.lights[i].position.xyz - fragPos;
        float distanceSquared = dot(toLight, toLight);
        if (distanceSquared <= LENGTH_EPSILON_SQUARED) {
            continue;
        }
        vec3 Lp = toLight * inversesqrt(distanceSquared);
        float diffp = max(dot(N, Lp), 0.0);
        if (diffp <= 0.0) {
            continue;
        }

        float attenuation = 1.0 / max(distanceSquared, MIN_LIGHT_DISTANCE_SQUARED);
        vec3 pointRadiance = point_lights.lights[i].color.rgb * intensity * attenuation;
        float specp = blinnPhongSpecular(N, Lp, V, shininess);
        result += pointRadiance * (diffp * albedo + specp * materialSpecular);
    }

    uint spotCount = min(pc.spotLightCount, uint(spot_lights.spotLights.length()));
    for (uint i = 0u; i < spotCount; ++i) {
        float intensity = spot_lights.spotLights[i].color.w;
        if (intensity <= 0.0) {
            continue;
        }

        vec3 spotDirection = spot_lights.spotLights[i].direction.xyz;
        float directionLengthSquared = dot(spotDirection, spotDirection);
        if (directionLengthSquared <= LENGTH_EPSILON_SQUARED) {
            continue;
        }
        spotDirection *= inversesqrt(directionLengthSquared);

        vec3 toLight = spot_lights.spotLights[i].position.xyz - fragPos;
        float distanceSquared = dot(toLight, toLight);
        if (distanceSquared <= LENGTH_EPSILON_SQUARED) {
            continue;
        }
        vec3 Ls = toLight * inversesqrt(distanceSquared);
        float diffs = max(dot(N, Ls), 0.0);
        if (diffs <= 0.0) {
            continue;
        }

        // Sort the cosines so reversed UI angles still define a valid cone.
        float cosA = clamp(spot_lights.spotLights[i].params.x, -1.0, 1.0);
        float cosB = clamp(spot_lights.spotLights[i].params.y, -1.0, 1.0);
        float cosInner = max(cosA, cosB);
        float cosOuter = min(cosA, cosB);
        float theta = dot(-Ls, spotDirection);
        float coneWidth = cosInner - cosOuter;
        float spotFactor;
        if (coneWidth <= 1e-6) {
            // Equal cone angles produce a deterministic hard edge.
            spotFactor = step(cosInner, theta);
        } else {
            spotFactor = clamp((theta - cosOuter) / coneWidth, 0.0, 1.0);
        }
        if (spotFactor <= 0.0) {
            continue;
        }

        float attenuation = 1.0 / max(distanceSquared, MIN_LIGHT_DISTANCE_SQUARED);
        vec3 spotRadiance = spot_lights.spotLights[i].color.rgb * intensity * attenuation * spotFactor;
        float specs = blinnPhongSpecular(N, Ls, V, shininess);
        result += spotRadiance * (diffs * albedo + specs * materialSpecular);
    }

    outColor = vec4(result, 1.0);
}
