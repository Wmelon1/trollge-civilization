"""Water, star dome and ink/bullet decals."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ue_common import *
M, NOISE, NOISEN = '/Game/Materials/', '/Game/Textures/Generated/T_NoisePack_M', '/Game/Textures/Generated/T_NoisePack_N'
mpc = EAL.load_asset(M + 'MPC_World')
SM, BM = unreal.MaterialShadingModel, unreal.BlendMode


def world(g, n):
    c = g.node(unreal.MaterialExpressionCollectionParameter, collection=mpc)
    c.set_editor_property('parameter_name', n)
    return c


g = Graph(M + 'M_Water', shading_model=SM.MSM_SINGLE_LAYER_WATER)
wp, t = g.node(unreal.MaterialExpressionWorldPosition), g.node(unreal.MaterialExpressionTime)
wd = world(g, 'Wind')
a = g.tex('NA', NOISEN, g.custom('return W.xy/900.0+float2(T*0.021,T*0.013);', {'W': wp, 'T': t}, 'float2', 'a'), 'normal')
b = g.tex('NB', NOISEN, g.custom('return W.yx/2300.0+float2(-T*0.011,T*0.017);', {'W': wp, 'T': t}, 'float2', 'b'), 'normal')
g.out('NORMAL', g.custom('float3 n=A+B; n.xy*=0.20*Wind; return normalize(float3(n.xy,1.6));', {'A': (a, 'RGB'), 'B': (b, 'RGB'), 'Wind': wd}, 'float3', 'n'))
g.out('BASE_COLOR', g.vector('Color', (.004, .012, .014, 1)))
g.out('ROUGHNESS', g.const(.045))
g.out('SPECULAR', g.const(.5))
g.out('METALLIC', g.const(0))
g.out('OPACITY', g.const(0))
o = g.node(unreal.MaterialExpressionSingleLayerWaterMaterialOutput)
g.link(g.vector('Scatter', (.0009, .0022, .0024, 1)), o, 'ScatteringCoefficients')
g.link(g.vector('Absorb', (.0110, .0046, .0040, 1)), o, 'AbsorptionCoefficients')
g.link(g.const(.25), o, 'PhaseG')
g.done()

g = Graph(M + 'M_Stars', blend_mode=BM.BLEND_ADDITIVE, shading_model=SM.MSM_UNLIT, two_sided=True)
g.m.set_editor_property('use_translucency_vertex_fog', False)
cv = g.node(unreal.MaterialExpressionCameraVectorWS)
g.out('EMISSIVE_COLOR', g.custom('''float3 d=normalize(-V); float3 c=0; if(d.z<0.02) return c;
for(int k=0;k<2;k++){ float s=k==0?95.0:210.0; float3 p=d*s; float3 i=floor(p); float3 f=frac(p)-0.5; float h=frac(sin(dot(i,float3(127.1,311.7,74.7)))*43758.5453);
float3 o=(frac(sin(float3(h*91.3,h*47.1,h*13.7))*float3(917.3,531.9,273.7))-0.5)*0.6; float r=length(f-o); float br=step(k==0?0.965:0.955,h)*smoothstep(0.16,0.0,r)*(0.55+0.45*sin(T*(2+h*5)+h*60)); c+=br*lerp(float3(0.7,0.82,1.0),float3(1.0,0.86,0.66),frac(h*37.0))*(k==0?1.5:0.6); }
float band=exp(-pow(abs(dot(d,normalize(float3(0.4,0.7,0.35)))),2.0)*22.0); c+=band*float3(0.010,0.012,0.018)*3.0; return c*N*smoothstep(0.02,0.22,d.z);''', {'V': cv, 'T': g.node(unreal.MaterialExpressionTime), 'N': world(g, 'Night')}, 'float3', 'stars'))
g.done()

for nm, ink in (('M_InkDecal', True), ('M_HoleDecal', False)):
    g = Graph(M + nm, material_domain=unreal.MaterialDomain.MD_DEFERRED_DECAL, blend_mode=BM.BLEND_TRANSLUCENT)
    uv = g.node(unreal.MaterialExpressionTextureCoordinate)
    rnd = g.node(unreal.MaterialExpressionDecalColor) if hasattr(unreal, 'MaterialExpressionDecalColor') else g.const(0)
    wp = g.node(unreal.MaterialExpressionActorPositionWS)
    nz = g.tex('Noise', NOISE, g.custom('return UV*0.35+frac(P.xy*0.0137);', {'UV': uv, 'P': wp}, 'float2', 'n'), 'masks')
    if ink:
        op = g.custom('float2 p=UV*2-1; float r=length(p); float a=atan2(p.y,p.x); float n=N.r*0.75+N.g*0.35; float e=0.52+0.30*(n-0.5)*2+0.12*sin(a*5+N.b*4); return smoothstep(e,e-0.10,r)*0.97;', {'UV': uv, 'N': (nz, 'RGB')}, 'float1', 'o')
        g.out('BASE_COLOR', g.vector('Ink', (.0035, .0035, .0045, 1)))
        g.out('ROUGHNESS', g.custom('return 0.10+N.r*0.18;', {'N': (nz, 'RGB')}, 'float1', 'r'))
    else:
        op = g.custom('float r=length(UV*2-1); return smoothstep(0.95,0.25,r+ (N.g-0.5)*0.4)*0.9;', {'UV': uv, 'N': (nz, 'RGB')}, 'float1', 'o')
        g.out('BASE_COLOR', g.custom('float r=length(UV*2-1); return lerp(float3(0.008,0.008,0.009),float3(0.10,0.095,0.09),smoothstep(0.15,0.6,r));', {'UV': uv}, 'float3', 'c'))
        g.out('ROUGHNESS', g.const(.9))
    g.out('OPACITY', op)
    g.done()
log('extra materials done')
