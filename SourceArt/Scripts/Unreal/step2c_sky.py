"""Night sky dome (stars, Milky Way, moon over the physical atmosphere) and project copies of the few engine assets used from code."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ue_common import *

for src, dst in (('/Engine/BasicShapes/Plane', '/Game/Meshes/Basic/SM_Plane'), ('/Engine/BasicShapes/Cube', '/Game/Meshes/Basic/SM_Cube'), ('/Engine/BasicShapes/Sphere', '/Game/Meshes/Basic/SM_Sphere')):
    if not EAL.does_asset_exist(dst):
        a = EAL.duplicate_asset(src, dst)
        EAL.save_loaded_asset(a, False)
        log('copied', dst, bool(a))

if not EAL.does_asset_exist('/Game/Materials/MI_Clouds'):
    c = unreal.load_object(None, '/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst')
    a = unreal.AssetToolsHelpers.get_asset_tools().duplicate_asset('MI_Clouds', '/Game/Materials', c)
    log('clouds', bool(a), a and EAL.save_loaded_asset(a, False))

g = Graph('/Game/Materials/M_SkyDome', shading_model=unreal.MaterialShadingModel.MSM_UNLIT, two_sided=True, is_sky=True)
V = g.node(unreal.MaterialExpressionCameraVectorWS)
T = g.node(unreal.MaterialExpressionTime)
night = g.scalar('Night', 0)
moon = g.vector('MoonDir', (.3, .2, .8, 1))
lit = g.vector('MoonSun', (.6, -.3, .4, 1))
stars = g.custom('''
if (Ni < .003) return 0;
float3 d = -normalize(Vw);
struct F {
    float h3(float3 p){ return frac(sin(dot(p, float3(127.1, 311.7, 74.7))) * 43758.5453); }
    float n3(float3 p){ float3 i = floor(p), f = frac(p); f = f*f*(3-2*f);
        return lerp(lerp(lerp(h3(i),h3(i+float3(1,0,0)),f.x),lerp(h3(i+float3(0,1,0)),h3(i+float3(1,1,0)),f.x),f.y),
                    lerp(lerp(h3(i+float3(0,0,1)),h3(i+float3(1,0,1)),f.x),lerp(h3(i+float3(0,1,1)),h3(i+float3(1,1,1)),f.x),f.y),f.z); }
    float fbm(float3 p){ float s = 0, a = .5; for (int k = 0; k < 5; ++k) { s += a * n3(p); p = p * 2.07 + 11.3; a *= .5; } return s; }
} f;
float3 a = abs(d);
float2 uv; float face;
if (a.z >= a.x && a.z >= a.y) { uv = d.xy / a.z; face = d.z > 0 ? 0 : 1; }
else if (a.x >= a.y) { uv = d.yz / a.x; face = d.x > 0 ? 2 : 3; }
else { uv = d.xz / a.y; face = d.y > 0 ? 4 : 5; }
float3 bn = normalize(float3(.42, .60, .66));
float b = dot(d, bn);
float cloud = f.fbm(d * 5.5 + 3.1);
float band = exp(-b * b * 11) * saturate(cloud * 1.9 - .42);
float dust = saturate(f.fbm(d * 11.0 + 9.7) * 2.4 - .85) * exp(-b * b * 60);
float3 col = band * (1 - .8 * dust) * lerp(float3(.55, .62, .95), float3(1.0, .82, .66), saturate(cloud * 1.6 - .5)) * .020;
float px = max(length(ddx(uv)), length(ddy(uv)));
px = px > .05 ? .0012 : px;
for (int L = 0; L < 3; ++L)
{
    float n = L == 0 ? 24.0 : L == 1 ? 58.0 : 118.0;
    float2 q = uv * n, c = floor(q), e = frac(q) - .5;
    float h = f.h3(float3(c, face * 17.0 + L * 5.3));
    float lim = L == 0 ? .13 : L == 1 ? .26 : .34 + band * .5;
    if (h < lim)
    {
        float r1 = frac(h * 917.31), r2 = frac(h * 3571.7), r3 = frac(h * 7919.3);
        float r = length(e - (float2(r1, r2) - .5) * .62);
        float s0 = L == 0 ? .040 : L == 1 ? .055 : .070;
        float s = max(s0, px * n * .75);
        float g1 = exp(-r * r / (s * s)) * (s0 * s0) / (s * s);
        float tw = .78 + .22 * sin(Tm * (1.5 + r1 * 5) + h * 990);
        float br = L == 0 ? .25 + 1.6 * r3 * r3 * r3 : L == 1 ? .10 + .34 * r3 * r3 : .05 + .10 * r3;
        col += g1 * tw * br * lerp(float3(1, .70, .46), float3(.62, .78, 1), r2);
    }
}
col *= saturate(d.z * 5 + .15);
float3 M = normalize(Md);
float m = dot(d, M);
float R = .026;
col += float3(.55, .66, .85) * (.030 * exp(-(1 - m) * 90) + .014 * exp(-(1 - m) * 9));
float3 rt = normalize(cross(float3(0, 0, 1), M)), up = cross(M, rt);
float2 p = float2(dot(d, rt), dot(d, up)) / sin(R);
float r2m = dot(p, p);
if (m > 0 && r2m < 1.12)
{
    float edge = saturate((1.0 - sqrt(r2m)) * R / max(1e-5, px * .9) + .5);
    float3 N = normalize(rt * p.x + up * p.y - M * sqrt(max(0, 1 - r2m)));
    float3 q3 = float3(p, sqrt(max(0, 1 - r2m)));
    float maria = saturate(f.fbm(q3 * 1.7 + 4.2) * 2.6 - .95);
    float cr = f.fbm(q3 * 7.0 + 1.3) * .5 + f.fbm(q3 * 19.0) * .25;
    float shade = saturate(dot(N, normalize(Ms)) * 1.6 + .12);
    float3 mo = lerp(float3(1.0, .97, .90), float3(.46, .47, .50), maria) * (.62 + cr) * shade * .40;
    col = lerp(col, mo, edge);
}
return col * Ni;
''', {'Vw': V, 'Tm': T, 'Ni': night, 'Md': moon, 'Ms': lit}, 'float3', 'NightSky')
sky = g.node(unreal.MaterialExpressionSkyAtmosphereViewLuminance)
disk = g.node(unreal.MaterialExpressionSkyAtmosphereLightDiskLuminance, light_index=0)
s1 = g.node(unreal.MaterialExpressionAdd)
g.link(sky, s1, 'A')
g.link(disk, s1, 'B')
s2 = g.node(unreal.MaterialExpressionAdd)
g.link(s1, s2, 'A')
g.link(stars, s2, 'B')
g.out('EMISSIVE_COLOR', s2)
g.done()
log('sky done')
