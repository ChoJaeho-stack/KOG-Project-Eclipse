#include "StageCapacity.h"

cbuffer FrameConstants : register(b0)
{
    row_major float4x4 worldViewProjection;
};

struct VertexInput
{
    float3 position : POSITION;
    float3 color : COLOR;
};

struct VertexOutput
{
    float4 position : SV_POSITION;
    float3 color : COLOR;
    float2 local : TEXCOORD0;
    float style : TEXCOORD1;
    float opacity : TEXCOORD2;
};

VertexOutput VSMain(VertexInput input)
{
    VertexOutput output;
    output.position = mul(float4(input.position, 1.0), worldViewProjection);
    output.color = input.color;
    output.local = input.position.xy;
    output.style = 0.0;
    output.opacity = 1.0;
    return output;
}

struct Instance
{
    float4 axes;
    float4 centerDepth;
    float4 tint;
    float4 parameters;
};

cbuffer StageConstants : register(b1)
{
    Instance instances[ECLIPSE_STAGE_CAPACITY];
};

VertexOutput VSStage(VertexInput input, uint instanceId : SV_InstanceID)
{
    VertexOutput output;
    Instance box = instances[instanceId];
    float2 contour = input.position.xy;
    if (box.tint.w == 0) contour = sign(contour) * min(1, abs(contour) / 0.64);
    if (box.tint.w == 2) contour *= rsqrt(max(dot(contour, contour), 0.0001));
    if (box.tint.w == 3) contour.x *= 0.76 - contour.y * 0.23;
    if (box.tint.w == 4) contour /= max(abs(contour.x) + abs(contour.y), 0.0001);
    if (box.tint.w == 7) contour /= max(abs(contour.x) + abs(contour.y), 0.0001);
    if (box.tint.w == 9) contour *= rsqrt(max(dot(contour, contour), 0.0001));
    float2 xy = box.centerDepth.xy + contour.x * box.axes.xy + contour.y * box.axes.zw;
    output.position = float4(xy, box.centerDepth.z + input.position.z * box.centerDepth.w, 1);
    output.color = box.tint.rgb * (0.77 + 0.23 * input.color);
    output.local = contour;
    output.style = box.tint.w;
    output.opacity = box.parameters.x;
    return output;
}

float4 PSMain(VertexOutput input) : SV_TARGET
{
    if (input.style == 5.0) {
        const float2 p = input.local;
        const float r = length(p);
        const float a = atan2(p.y, p.x);
        const float ringOuter = 1.0 - smoothstep(0.023, 0.064, abs(r - 0.78));
        const float ringInner = 1.0 - smoothstep(0.020, 0.056, abs(r - 0.57));
        const float ringCore = 1.0 - smoothstep(0.020, 0.052, abs(r - 0.31));
        const float sector = 1.0 - smoothstep(0.04, 0.15, abs(frac(abs(a) * 12.0 / 6.2831853) - 0.5));
        const float spokes = sector * smoothstep(0.37, 0.48, r) * (1.0 - smoothstep(0.54, 0.72, r));
        const float teeth = (1.0 - smoothstep(0.025, 0.085, abs(frac(abs(a) * 24.0 / 6.2831853) - 0.5)))
            * (1.0 - smoothstep(0.84, 0.94, r)) * smoothstep(0.72, 0.79, r);
        const float runeArc = (1.0 - smoothstep(0.022, 0.078,
            abs(frac(abs(a) * 8.0 / 6.2831853) - 0.5)))
            * (1.0 - smoothstep(0.018, 0.055, abs(r - (0.67 + 0.035 * sin(a * 3.0)))));
        const float glyph = (1.0 - smoothstep(0.035, 0.13,
            abs(frac(abs(a) * 16.0 / 6.2831853) - 0.5)))
            * smoothstep(0.72, 0.80, r) * (1.0 - smoothstep(0.84, 0.91, r));
        const float ink = saturate(max(max(ringOuter * 0.90, ringInner * 0.70),
            max(ringCore * 0.76, max(spokes * 0.90, max(teeth, max(runeArc * 0.52, glyph * 0.64))))));
        clip(ink - 0.025);
        const float gold = saturate(ringOuter * 0.76 + teeth * 0.68 + glyph * 0.42);
        float3 color = lerp(float3(0.33, 0.19, 0.83), float3(0.95, 0.68, 0.25), gold);
        color = lerp(color, float3(0.91, 0.85, 1.0), saturate(ringCore * 0.72 + spokes * 0.30 + runeArc * 0.18));
        return float4(color, saturate(ink * input.opacity * 1.15));
    }
    if (input.style == 6.0) {
        const float2 p = input.local;
        const float wave = 0.07 * sin((p.y + 1.0) * 4.8);
        const float taper = 0.88 - abs(p.y) * 0.25;
        const float outer = 1.0 - smoothstep(taper * 0.56, taper, abs(p.x - wave));
        const float core = 1.0 - smoothstep(0.11, 0.50, abs(p.x - wave * 0.28));
        const float inner = 1.0 - smoothstep(0.37, 0.74, abs(p.x - wave * 0.20));
        const float heightFade = 0.74 + 0.26 * (1.0 - abs(p.y));
        clip(outer * input.opacity - 0.015);
        float3 color = lerp(float3(0.28, 0.16, 0.88), float3(0.34, 0.58, 1.0), saturate((p.y + 1.0) * 0.58));
        color = lerp(color, float3(0.77, 0.86, 1.0), inner * 0.82);
        color = lerp(color, float3(1.0, 0.99, 0.96), core * 0.98);
        return float4(color, saturate(outer * (0.63 + 0.28 * inner + 0.42 * core) * heightFade * input.opacity));
    }
    if (input.style == 7.0) {
        const float2 p = input.local;
        const float edge = 1.0 - saturate(abs(p.x) + abs(p.y));
        clip(edge - 0.015);
        const float core = 1.0 - smoothstep(0.0, 0.48, abs(p.x + p.y * 0.42));
        const float3 color = lerp(input.color, float3(1.0, 0.97, 1.0), core * 0.78);
        return float4(color, saturate(edge * input.opacity));
    }
    if (input.style == 8.0) {
        const float2 p = abs(input.local);
        const float vertical = (1.0 - smoothstep(0.08, 0.24, p.x)) * (1.0 - smoothstep(0.36, 0.96, p.y));
        const float horizontal = (1.0 - smoothstep(0.08, 0.24, p.y)) * (1.0 - smoothstep(0.36, 0.96, p.x));
        const float diagonalA = (1.0 - smoothstep(0.025, 0.12, abs(p.x - p.y)))
            * (1.0 - smoothstep(0.32, 0.70, p.x + p.y));
        const float diagonalB = (1.0 - smoothstep(0.025, 0.12, abs(p.x + p.y - 0.16)))
            * (1.0 - smoothstep(0.30, 0.64, p.x + p.y));
        const float ink = saturate(max(max(vertical, horizontal) * 0.88, max(diagonalA, diagonalB) * 0.70));
        clip(ink * input.opacity - 0.012);
        const float core = 1.0 - smoothstep(0.0, 0.28, length(input.local));
        const float3 color = lerp(input.color, float3(1.0, 0.97, 1.0), core * 0.80);
        return float4(color, saturate(ink * input.opacity));
    }
    if (input.style == 9.0) {
        const float radius = length(input.local);
        const float glow = 1.0 - smoothstep(0.06, 1.0, radius);
        const float core = 1.0 - smoothstep(0.0, 0.72, radius);
        const float3 color = lerp(input.color, float3(1.0, 0.96, 1.0), core * 0.68);
        return float4(color, saturate(glow * input.opacity * 0.82));
    }
    return float4(input.color, input.opacity);
}

Texture2D overlayTexture : register(t0);
SamplerState overlaySampler : register(s0);

struct OverlayVertex
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
};

OverlayVertex VSOverlay(uint id : SV_VertexID)
{
    OverlayVertex result;
    result.uv = float2((id << 1) & 2, id & 2);
    result.position = float4(result.uv * float2(2, -2) + float2(-1, 1), 0, 1);
    return result;
}

cbuffer PanelFade : register(b8) { float4 panelFade; }
float4 PSOverlay(OverlayVertex input) : SV_TARGET
{
    float4 pixel = overlayTexture.Sample(overlaySampler, input.uv);
    pixel.a *= panelFade.x > 0.0 ? panelFade.x : 1.0;
    return pixel;
}

cbuffer SpriteConstants : register(b2)
{
    float4 spriteRect;
    float4 spriteUv;
};

OverlayVertex VSSprite(uint id : SV_VertexID)
{
    const float2 corners[6] = {
        float2(0, 0), float2(1, 0), float2(0, 1),
        float2(0, 1), float2(1, 0), float2(1, 1)
    };
    const float2 corner = corners[id];
    OverlayVertex output;
    output.position = float4(spriteRect.xy + corner * spriteRect.zw * float2(1, -1),
        (20.0 - 0.69 - 0.1) / (50.0 - 0.1), 1);
    output.uv = spriteUv.xy + corner * spriteUv.zw;
    return output;
}

// RGB carries the scene tint. W is zero for the figure and the opacity for a contact shadow.
cbuffer HdLight : register(b9) { float4 hdLight; }
float4 PSPlayerHD(OverlayVertex input) : SV_TARGET
{
    if (hdLight.w > 0.0) {
        const float2 offset = input.uv * 2.0 - 1.0;
        const float falloff = saturate(1.0 - dot(offset, offset));
        const float alpha = falloff * falloff * hdLight.w;
        return float4(float3(.022, .025, .043) * alpha, alpha);
    }
    const float4 center = overlayTexture.Sample(overlaySampler, input.uv);
    const float4 pixel = center;
    const float rimAmount = hdLight.w < 0.0 ? lerp(.10, .23, saturate(-hdLight.w)) : .10;
    const float rim = saturate(-ddy(pixel.a)) * rimAmount;
    return float4(min(pixel.a, pixel.rgb * hdLight.rgb + float3(1.0, .88, .72) * rim * pixel.a), pixel.a);
}

struct ForestInstance
{
    float4 rect;
    float4 uv;
    float4 color;
};

cbuffer ForestConstants : register(b3)
{
    ForestInstance forestQuads[ECLIPSE_FOREST_CAPACITY];
};

struct ForestVertex
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
    float4 color : COLOR;
};

ForestVertex VSForest(uint id : SV_VertexID, uint instanceId : SV_InstanceID)
{
    const float2 corners[6] = {
        float2(0, 0), float2(1, 0), float2(0, 1),
        float2(0, 1), float2(1, 0), float2(1, 1)
    };
    const float2 corner = corners[id];
    const ForestInstance quad = forestQuads[instanceId];
    ForestVertex output;
    output.position = float4(quad.rect.xy + corner * quad.rect.zw * float2(1, -1), 0.5, 1);
    output.uv = quad.uv.xy + corner * quad.uv.zw;
    output.color = quad.color;
    return output;
}

float4 PSGuardian(ForestVertex input) : SV_TARGET
{
    float4 pixel = overlayTexture.Sample(overlaySampler, input.uv);
    if (input.color.r > 1.5 && pixel.a > 0.005)
    {
        float3 straight = pixel.rgb / pixel.a;
        float brightness = max(straight.r, straight.b);
        float aura = smoothstep(0.30, 0.72, brightness)
                   * smoothstep(0.10, 0.42, straight.b - straight.g)
                   * smoothstep(0.08, 0.53, straight.r - straight.g);
        float3 hue = input.color.r < 2.5 ? float3(1, 0.65, 0.20) : float3(1, 0.23, 0.13);
        pixel.rgb = lerp(pixel.rgb, brightness * hue * pixel.a, aura * 0.90);
    }
    return pixel * input.color.a;
}

float4 PSForest(ForestVertex input) : SV_TARGET
{
    return overlayTexture.Sample(overlaySampler, input.uv) * input.color;
}

cbuffer CharacterTransforms : register(b4)
{
    row_major float4x4 characterClip;
    row_major float4x4 characterWorld;
};

cbuffer CharacterMaterial : register(b5)
{
    float4 baseColor;
    float unlit;
    float alphaCutoff;
    float metallic;
    float roughness;
    float skin;
    float costumeLighting;
    float2 materialPadding;
};

cbuffer CharacterBones : register(b6)
{
    row_major float4x4 jointPalette[192];
};

cbuffer CharacterLighting : register(b7)
{
    float4 ambientColor;
    float4 keyColor;
    float4 shadowRect;
    float4 shadowInfo;
};

struct CharacterVertex
{
    float3 position : POSITION;
    float3 normal : NORMAL;
    uint4 joints : BLENDINDICES;
    float4 weights : BLENDWEIGHT;
    float2 uv : TEXCOORD0;
};
struct CharacterPixel
{
    float4 position : SV_POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD0;
};

CharacterPixel VSCharacter(CharacterVertex input)
{
    CharacterPixel output;
    float4 position = float4(input.position, 1);
    float3 normal = input.normal;
    if (dot(input.weights, float4(1,1,1,1)) > 0)
    {
        position = 0;
        normal = 0;
        [unroll]
        for (uint i = 0; i < 4; ++i)
        {
            const row_major float4x4 joint = jointPalette[input.joints[i]];
            position += input.weights[i] * mul(float4(input.position,1), joint);
            normal += input.weights[i] * mul(float4(input.normal,0), joint).xyz;
        }
    }
    output.position = mul(position, characterClip);
    output.normal = mul(float4(normal, 0), characterWorld).xyz;
    output.uv = input.uv;
    return output;
}

float3 DisplayColor(float3 color)
{
    color = saturate(color);
    return lerp(color * 12.92, 1.055 * pow(color, 1.0 / 2.4) - .055, step(.0031308, color));
}

float4 PSCharacter(CharacterPixel input) : SV_TARGET
{
    float4 color = baseColor * overlayTexture.Sample(overlaySampler, input.uv);
    if (alphaCutoff >= 0) clip(color.a - alphaCutoff);
    const float opacity = alphaCutoff < -1.5 ? color.a : 1.0;
    if (alphaCutoff < -1.5) clip(opacity - 0.001);
    if (costumeLighting > .5)
    {
        float3 normal = normalize(input.normal);
        float tone = smoothstep(-0.38, 0.60, dot(normal,float3(-.27,.51,-.82)));
        float facing = abs(normal.z);
        float contour = smoothstep(0.015,0.20,facing);
        float light = lerp(.78,.88,skin) + lerp(.22,.12,skin)*tone;
        float3 tint = lerp(ambientColor.rgb,keyColor.rgb,tone*.53);
        float3 shaded = color.rgb * light * lerp(float3(1,1,1),tint,.38);
        shaded *= lerp(.89,1,contour);
        return float4(DisplayColor(shaded),opacity);
    }
    if (unlit > .5) return float4(DisplayColor(color.rgb),opacity);

    float3 n = input.normal * rsqrt(max(dot(input.normal, input.normal),0.00001));
    const float3 light = float3(-.28,.46,-.84);
    float face = saturate(-n.z);
    float key = smoothstep(-.28,.78,dot(n,light));
    float diffuse = lerp(.57,.64,skin) + .37*key + (.035+.075*skin)*face;
    float3 lit = color.rgb * diffuse * lerp(ambientColor.rgb,keyColor.rgb,key*.68);
    float facing = saturate(abs(n.z));
    float contour = smoothstep(0,.14,facing);
    float rim = smoothstep(.30,.80,1-facing)*saturate(.58+dot(n,float3(.78,.53,.14)));
    lit = lerp(lit * (.82+.18*contour), lit + .12*lit*ambientColor.rgb,rim*.64);

    // The metal lobe is stronger and narrower. Skin and rough cloth stay matte.
    float highlight = saturate(dot(n,float3(-.145,.237,-.961)));
    float h2=highlight*highlight;
    float h4=h2*h2;
    float h8=h4*h4;
    float sheen=lerp(h8*h8,h4,roughness);
    float strength=lerp(.045*(1-roughness)*(1-.72*skin),.15,metallic);
    lit += lerp(keyColor.rgb,color.rgb,metallic*.86)*strength*sheen;
    return float4(DisplayColor(lit),opacity);
}

OverlayVertex VSContact(uint id : SV_VertexID)
{
    const float2 corners[6] = {
        float2(-1,-1),float2(1,-1),float2(-1,1),
        float2(-1,1),float2(1,-1),float2(1,1)
    };
    OverlayVertex output;
    output.uv=corners[id];
    output.position=float4(shadowRect.xy+output.uv*shadowRect.zw,shadowInfo.x,1);
    return output;
}

float4 PSContact(OverlayVertex input) : SV_TARGET
{
    const float radial=saturate(1-dot(input.uv,input.uv));
    const float alpha=shadowInfo.y*radial*radial;
    return float4(float3(.025,.031,.045)*alpha,alpha);
}
ForestVertex VSEnemy(uint id : SV_VertexID,uint instanceId : SV_InstanceID)
{
    ForestVertex output=VSForest(id,instanceId);
    output.position.z=(20.0-.43-.1)/(50.0-.1);
    return output;
}

struct MagicQuad
{
    float4 position;
    float4 transform;
    float4 uv;
};
cbuffer MagicConstants : register(b10) { MagicQuad magicQuads[16]; }

struct MagicVertex
{
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD0;
    nointerpolation float opacity : TEXCOORD1;
};

MagicVertex VSMagic(uint id : SV_VertexID, uint instance : SV_InstanceID)
{
    const float2 corners[6] = {
        float2(0, 0), float2(1, 0), float2(0, 1),
        float2(0, 1), float2(1, 0), float2(1, 1)
    };
    const MagicQuad effect = magicQuads[instance];
    const float2 corner = corners[id];
    const float2 local = (corner * 2.0 - 1.0) * effect.transform.xy * float2(1, -1);
    float s, c;
    sincos(effect.transform.z, s, c);
    const float2 offset = float2(c * local.x - s * local.y, s * local.x + c * local.y);
    MagicVertex output;
    output.position = float4(effect.position.xy + offset * effect.position.zw, 0, 1);
    output.uv = effect.uv.xy + corner * effect.uv.zw;
    output.opacity = effect.transform.w;
    return output;
}

float4 PSMagic(MagicVertex input) : SV_TARGET
{
    return overlayTexture.Sample(overlaySampler, input.uv) * input.opacity;
}



struct FloraQuad
{
    float4 position;
    float4 transform;
    float4 uv;
    float4 style; // primitive, animation phase, strength, palette index
};
cbuffer FloraConstants : register(b11) { FloraQuad floraQuads[40]; }

struct FloraVertex
{
    float4 position : SV_POSITION;
    float2 local : TEXCOORD0;
    nointerpolation float4 uv : TEXCOORD1;
    nointerpolation float4 style : TEXCOORD2;
    nointerpolation float opacity : TEXCOORD3;
};

FloraVertex VSFlora(uint id : SV_VertexID, uint instance : SV_InstanceID)
{
    const float2 corners[6] = {
        float2(0, 0), float2(1, 0), float2(0, 1),
        float2(0, 1), float2(1, 0), float2(1, 1)
    };
    const FloraQuad effect = floraQuads[instance];
    const float2 corner = corners[id];
    const float2 p = (corner * 2 - 1) * effect.transform.xy * float2(1, -1);
    float s, c;
    sincos(effect.transform.z, s, c);
    FloraVertex result;
    result.position = float4(effect.position.xy + float2(c*p.x-s*p.y, s*p.x+c*p.y)*effect.position.zw, 0, 1);
    result.local = corner;
    result.uv = effect.uv;
    result.style = effect.style;
    result.opacity = effect.transform.w;
    return result;
}

float FloraMask(float2 p, float2 center, float2 radius)
{
    return 1 - smoothstep(.10, 1, length((p - center) / radius));
}

float FloraStroke(float distance, float width, float feather)
{
    return 1 - smoothstep(width, width + feather, abs(distance));
}

float4 PSFlora(FloraVertex input) : SV_TARGET
{
    const uint shape = (uint)input.style.x;
    const float phase = input.style.y;
    if (shape == 0 || shape >= 6) {
        float2 sampleAt = input.local;
        if (shape == 6) {
            const float2 p = input.local;
            const float leftHair = FloraMask(p, float2(.195,.325), float2(.175,.155));
            const float rightHair = FloraMask(p, float2(.866,.338), float2(.128,.165));
            const float skirt = max(FloraMask(p,float2(.34,.635),float2(.161,.193)),
                FloraMask(p,float2(.807,.631),float2(.163,.206)));
            const float chest = FloraMask(p,float2(.595,.255),float2(.099,.050));
            const float2 hairFlow = float2(.008,.003) * (leftHair * sin(phase*2.08 + p.y*7)
                - rightHair * sin(phase*2.48 + p.y*8 + .7));
            const float2 clothFlow = float2(.0055,.0042) * skirt * sin(phase*1.72 - p.x*4 + p.y*6);
            sampleAt = saturate(p + hairFlow + clothFlow + float2(0,.0038)*chest*sin(phase*2.72));
        }
        float opacity = input.opacity;
        if (shape == 7) {
            const float focus = FloraMask(input.local,float2(.49,.46),float2(.26,.35));
            // Quiet the space behind the face, and leave the floor to the moving sigil.
            opacity *= (1-.70*focus) * (1-smoothstep(.69,.93,input.local.y));
        }
        return overlayTexture.Sample(overlaySampler, input.uv.xy + input.uv.zw * sampleAt) * opacity;
    }

    const float2 p = 2 * input.local - 1;
    const float radius = length(p);
    static const float3 palette[4] = {
        float3(1,.24,.76), float3(1,.88,.48), float3(.74,1,.60), float3(.49,.84,1)
    };
    float3 tint = palette[min((uint)input.style.w,3u)];
    float core = 0, glow = 0;
    if (shape == 1) {
        // The runes rotate in the circle's own plane, then project onto the elliptical quad.
        const float theta = atan2(p.y,p.x) + phase;
        const float runes = abs(cos(theta*8));
        tint = lerp(tint,palette[1],.11+.34*pow(runes,8));
        const float scallop = .48 + .16 * abs(cos(theta*6));
        core = max(max(FloraStroke(radius-.82,.011,.023),FloraStroke(radius-.69,.010,.018)),
            max(FloraStroke(radius-scallop,.012,.019),
                FloraStroke(radius-.75,.021,.026)*smoothstep(.84,.98,runes)));
        glow = max(FloraStroke(radius-.76,.062,.15), .7 * FloraStroke(radius-scallop,.026,.14));
    } else if (shape == 2) {
        const float envelope = pow(saturate(1-abs(p.y)),1.25);
        const float rayDistance = abs(p.x + .14*sin(phase + p.y*2.1));
        core = FloraStroke(rayDistance,.040,.16)*envelope;
        glow = FloraStroke(rayDistance,.13,.63)*envelope;
    } else if (shape == 3) {
        const float flutter = .54 + .46 * abs(sin(phase));
        const float2 wing = float2(abs(p.x) / flutter,p.y);
        const float top = length((wing-float2(.41,-.24))/float2(.43,.47));
        const float lower = length((wing-float2(.30,.31))/float2(.32,.31));
        const float silhouette = min(top,lower);
        const float fill = 1-smoothstep(.65,1.05,silhouette);
        core = max(FloraStroke(silhouette-.86,.020,.13),.48*fill);
        core = max(core, FloraStroke(p.x,.043,.075)*(1-smoothstep(.38,.62,abs(p.y))));
        glow = .72 * (1-smoothstep(.65,1.21,silhouette));
    } else if (shape == 4) {
        const float petal = abs(p.x + .16*p.y*p.y) + .52*p.y*p.y;
        core = max(.7*(1-smoothstep(.30,.51,petal)),FloraStroke(petal-.45,.030,.09));
        glow = .6*(1-smoothstep(.38,.68,petal));
        core *= 1-smoothstep(.61,1,abs(p.y));
        glow *= 1-smoothstep(.61,1,abs(p.y));
    } else {
        const float2 a = abs(p);
        const float halo = saturate(1-radius);
        core = max(FloraStroke(a.x,.020,.13)*pow(saturate(1-a.y),1.9),
            FloraStroke(a.y,.02,.13)*pow(saturate(1-a.x),1.9));
        core = max(core,pow(halo,5));
        glow = halo*halo;
    }
    const float weight = saturate(max(.64*glow,core) * input.opacity);
    const float3 pigment = lerp(tint, float3(1,.99,.97), saturate(core * input.style.z));
    return float4(pigment * weight, weight);
}

