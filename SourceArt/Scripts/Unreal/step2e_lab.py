"""Materials of the Soldier Lab: buttons that glow one by one, the energy barrier, and the thin shells over a body (light, diamond, frost, darkness)."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ue_common import *
M = '/Game/Materials/'
NOISE = '/Game/Textures/Generated/T_NoisePack_M'
BM, SM = unreal.BlendMode, unreal.MaterialShadingModel
mpc = EAL.load_asset(M + 'MPC_World')


def usage(m, names):
    for u in names:
        m.set_editor_property('used_with_' + u, True)


def world(g, name):
    n = g.node(unreal.MaterialExpressionCollectionParameter, collection=mpc)
    n.set_editor_property('parameter_name', name)
    return n


# ---- buttons: per instance data = colour, strength
g = Graph(M + 'M_LabButton')
usage(g.m, ('instanced_static_meshes', 'nanite'))
pid = [g.node(unreal.MaterialExpressionPerInstanceCustomData, data_index=i, const_default_value=d) for i, d in enumerate((.2, .9, .8, 1.0))]
col = g.custom('return float3(R,G,B);', {'R': pid[0], 'G': pid[1], 'B': pid[2]}, 'float3', 'rgb')
vc = g.node(unreal.MaterialExpressionVertexColor)
g.out('EMISSIVE_COLOR', g.custom('return C*S*(0.35+0.65*VC.r);', {'C': col, 'S': pid[3], 'VC': (vc, '')}, 'float3', 'e'))
g.out('BASE_COLOR', g.custom('return C*0.22+0.03;', {'C': col}, 'float3', 'b'))
g.out('ROUGHNESS', g.const(.28))
g.done()

# ---- the panel of the console: clean and dark, it has to be read
g = Graph(M + 'M_LabPanel')
usage(g.m, ('instanced_static_meshes', 'nanite'))
nzp = g.tex('Noise', NOISE, g.custom('return UV*3.0;', {'UV': g.node(unreal.MaterialExpressionTextureCoordinate)}, 'float2', 'nuv'), 'masks')
g.out('BASE_COLOR', g.vector('Color', (.0075, .010, .0125, 1)))
g.out('ROUGHNESS', g.custom('return 0.50+(N.r-0.5)*0.14;', {'N': (nzp, 'RGB')}, 'float1', 'r'))
g.out('SPECULAR', g.const(.22))
instance(M + 'MI_LabPanel', g.done())

# ---- energy barrier: a sphere of hexagons that lights up where the edge is, and everywhere when it is hit
g = Graph(M + 'M_LabBarrier', blend_mode=BM.BLEND_TRANSLUCENT, shading_model=SM.MSM_UNLIT, two_sided=False)
usage(g.m, ('instanced_static_meshes',))
lp = g.node(unreal.MaterialExpressionLocalPosition)
f = g.node(unreal.MaterialExpressionFresnel, exponent=2.6, base_reflect_fraction=.02)
hx = g.custom('''float3 n=normalize(L); float2 p=float2(atan2(n.y,n.x)*5.5,asin(clamp(n.z,-1,1))*5.8);
float2 s=float2(1.0,1.7320508); float4 hC=floor(float4(p,p-float2(0.5,1.0))/s.xyxy)+0.5;
float4 h=float4(p-hC.xy*s,p-(hC.zw+0.5)*s); float2 q=dot(h.xy,h.xy)<dot(h.zw,h.zw)?h.xy:h.zw;
q=abs(q); float d=max(dot(q,s*0.5),q.x); float edge=smoothstep(0.40,0.49,d);
float wave=0.5+0.5*sin(n.z*7.0-T*2.6); return edge*(0.35+0.65*wave);''', {'L': lp, 'T': g.node(unreal.MaterialExpressionTime)}, 'float1', 'hex')
amt, hit = g.scalar('Amount', .35), g.scalar('Hit', 0)
g.out('EMISSIVE_COLOR', g.custom('return C*(0.5+F*2.2+H*1.1+Hit*2.5)*lerp(3.2,1,Nt);', {'C': g.vector('Color', (.10, .62, 1, 1)), 'F': f, 'H': hx, 'Hit': hit, 'Nt': world(g, 'Night')}, 'float3', 'e'))
g.out('OPACITY', g.custom('return saturate(A*(F*0.95+H*0.30+0.03)+Hit*(0.10+H*0.45+F*0.4));', {'A': amt, 'F': f, 'H': hx, 'Hit': hit}, 'float1', 'o'))
g.done()

# ---- a thin shell over a whole body
g = Graph(M + 'M_LabShell', blend_mode=BM.BLEND_TRANSLUCENT, shading_model=SM.MSM_UNLIT, two_sided=False)
usage(g.m, ('skeletal_mesh', 'instanced_static_meshes'))
uv = g.node(unreal.MaterialExpressionTextureCoordinate)
tm = g.node(unreal.MaterialExpressionTime)
nz = g.tex('Noise', NOISE, g.custom('return UV*S+float2(0,T*V);', {'UV': uv, 'S': g.scalar('NoiseScale', 2), 'T': tm, 'V': g.scalar('NoiseSpeed', 0)}, 'float2', 'nuv'), 'masks')
rim = g.custom('return pow(1-saturate(abs(dot(N,V))),P);', {'N': g.node(unreal.MaterialExpressionPixelNormalWS), 'V': g.node(unreal.MaterialExpressionCameraVectorWS), 'P': g.scalar('Power', 2.2)}, 'float1', 'rim')
wp = g.node(unreal.MaterialExpressionWorldPosition)
band = g.custom('return smoothstep(0.80,0.97,frac(W.z/17.0-T*1.5))*B;', {'W': wp, 'T': tm, 'B': g.scalar('Bands', 0)}, 'float1', 'band')
spark = g.custom('float s=sin(UV.x*91+T*1.3)*sin(UV.y*83-T*0.9)*sin((UV.x+UV.y)*57+V.x*9+V.y*7); return smoothstep(0.55,0.80,abs(s))*A;', {'UV': uv, 'T': tm, 'V': g.node(unreal.MaterialExpressionCameraVectorWS), 'A': g.scalar('Sparkle', 0)}, 'float1', 'spark')
g.out('EMISSIVE_COLOR', g.custom('return (C*(0.5+N.r*0.9)+Rc*(R*1.5+B*0.9+K*3.0))*S*lerp(2.8,1,Nt);', {'C': g.vector('Color', (.2, .8, 1, 1)), 'Rc': g.vector('RimColor', (.4, .9, 1, 1)), 'N': (nz, 'RGB'), 'R': rim, 'B': band, 'K': spark, 'S': g.scalar('Strength', 1), 'Nt': world(g, 'Night')}, 'float3', 'e'))
g.out('OPACITY', g.custom('return saturate((Fill*(0.45+N.r*1.1)+Rim*R+B*0.35+K*0.6)*A);', {'Fill': g.scalar('Fill', .1), 'Rim': g.scalar('Rim', .8), 'N': (nz, 'RGB'), 'R': rim, 'B': band, 'K': spark, 'A': g.scalar('Amount', 1)}, 'float1', 'o'))
shell = g.done()
instance(M + 'MI_LabGlow', shell, dict(Fill=.05, Rim=.70, Power=1.9, Bands=1, Strength=.75, NoiseScale=3, NoiseSpeed=.6), {'Color': (.2, .8, 1), 'RimColor': (.4, .9, 1)})
instance(M + 'MI_LabDiamond', shell, dict(Fill=.52, Rim=.85, Power=1.6, Sparkle=1, Strength=.62, NoiseScale=5), {'Color': (.30, .52, .66), 'RimColor': (.62, .88, 1)})
instance(M + 'MI_LabFrost', shell, dict(Fill=.55, Rim=.60, Power=2.2, Sparkle=.35, Strength=.60, NoiseScale=2.5), {'Color': (.42, .60, .74), 'RimColor': (.66, .88, 1)})
instance(M + 'MI_LabVeil', shell, dict(Fill=1.15, Rim=.35, Power=3.2, Strength=.6, NoiseScale=1.6, NoiseSpeed=.10), {'Color': (.0015, .001, .003), 'RimColor': (.07, .02, .13)})
log('lab materials done')
