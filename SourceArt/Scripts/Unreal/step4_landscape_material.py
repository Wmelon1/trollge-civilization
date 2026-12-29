"""Six-layer terrain material: height-aware blending, macro variation, distance re-tiling, slope projected rock, wetness, grass output."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ue_common import *
S, M = '/Game/Textures/Surfaces/T_', '/Game/Materials/'
NOISE = '/Game/Textures/Generated/T_NoisePack_M'
mpc = EAL.load_asset(M + 'MPC_World')
LAYERS = [('Grass', 'leafy_grass', 2.6), ('Forest', 'forrest_ground_01', 3.2), ('Dirt', 'dry_ground_rocks', 3.4), ('Rock', 'aerial_rocks_02', 16.0), ('Road', 'asphalt_02', 5.0), ('Gravel', 'rocky_trail_02', 3.0)]
g = Graph(M + 'M_Landscape')
g.m.set_editor_property('used_with_nanite', True)
wp = g.node(unreal.MaterialExpressionWorldPosition)
wn = g.node(unreal.MaterialExpressionVertexNormalWS)
dep = g.node(unreal.MaterialExpressionPixelDepth)
far = g.custom('return saturate((D-2500)/9000);', {'D': dep}, 'float1', 'far')
macro = g.tex('MacroA', NOISE, g.custom('return W.xy/21000.0;', {'W': wp}, 'float2', 'm1'), 'masks')
macro2 = g.tex('MacroB', NOISE, g.custom('return W.xy/3700.0;', {'W': wp}, 'float2', 'm2'), 'masks')
W = {n: g.node(unreal.MaterialExpressionLandscapeLayerSample, parameter_name=n) for n, _, _ in LAYERS}
D, N, A = {}, {}, {}
for n, t, size in LAYERS:
    if n == 'Rock':
        uvx = g.custom(f'return W.yz/{size * 100:.1f}*float2(1,-1);', {'W': wp}, 'float2', 'ux')
        uvy = g.custom(f'return W.xz/{size * 100:.1f}*float2(1,-1);', {'W': wp}, 'float2', 'uy')
        w = g.custom('float2 a=pow(abs(N.xy)+0.001,4); return a.x/(a.x+a.y);', {'N': wn}, 'float1', 'biw')
        for store, tag, kind in ((D, 'D', 'color'), (N, 'N', 'normal'), (A, 'ARM', 'masks')):
            a, b = g.tex(f'{n}X_{tag}', S + t + '_' + tag, uvx, kind), g.tex(f'{n}Y_{tag}', S + t + '_' + tag, uvy, kind)
            mixed = g.custom('return lerp(B,A,W);', {'A': (a, 'RGB'), 'B': (b, 'RGB'), 'W': w}, 'float3', 'bi')
            if tag == 'D':
                ub = g.custom('float3 p=W/5300.0; return float2(p.x*0.6+p.y*0.8+p.z*0.35,p.z*0.9-p.x*0.25+p.y*0.2);', {'W': wp}, 'float2', 'ub')
                big = g.tex('Rock_Big', S + 'rock_boulder_dry_D', ub)
                mixed = g.custom('float l=dot(Bg,.333.xxx); float m=saturate(M.r*1.8-0.45); return lerp(A,Bg*float3(0.62,0.60,0.56),0.35+0.45*m)*lerp(0.72,1.22,M2.g)*(0.65+l*0.55);', {'A': mixed, 'Bg': (big, 'RGB'), 'M': (macro2, 'RGB'), 'M2': (macro, 'RGB')}, 'float3', 'rk')
            store[n] = (mixed, '')
    else:
        uv = g.custom(f'return W.xy/{size * 100:.1f};', {'W': wp}, 'float2', 'uv')
        D[n] = (g.tex(f'{n}_D', S + t + '_D', uv), 'RGB')
        N[n] = (g.tex(f'{n}_N', S + t + '_N', uv, 'normal'), 'RGB')
        A[n] = (g.tex(f'{n}_ARM', S + t + '_ARM', uv, 'masks'), 'RGB')
        if n in ('Grass', 'Forest', 'Dirt'):
            uf = g.custom(f'float2 p=W.xy/{size * 730:.1f}; return float2(p.x*0.8-p.y*0.6,p.x*0.6+p.y*0.8);', {'W': wp}, 'float2', 'uvf')
            fa = g.tex(f'{n}_Far', S + t + '_D', uf)
            D[n] = (g.custom('return lerp(A,(A*0.35+B*0.65),F);', {'A': D[n], 'B': (fa, 'RGB'), 'F': far}, 'float3', 'df'), '')
names = [n for n, _, _ in LAYERS]
# height-aware weights: brighter/rougher texels of a layer win at the borders
wa = g.custom('''float4 h=float4(dot(dG,.33.xxx),dot(dF,.33.xxx),dot(dD,.33.xxx),dot(dR,.33.xxx))*1.6; float2 h2=float2(dot(dO,.33.xxx),dot(dV,.33.xxx))*1.6;
float4 w=float4(wG,wF,wD,wR); float2 v=float2(wO,wV); w=w*(0.35+h)+w*w; v=v*(0.35+h2)+v*v; float m=max(max(max(w.x,w.y),max(w.z,w.w)),max(v.x,v.y))-0.24;
w=max(w-m,0); v=max(v-m,0); float s=dot(w,1.0.xxxx)+v.x+v.y+1e-4; return w/s;''',
              {**{f'd{k}': D[n] for k, n in zip('GFDROV', names)}, **{f'w{k}': W[n] for k, n in zip('GFDROV', names)}}, 'float4', 'wA')
wb = g.custom('''float4 h=float4(dot(dG,.33.xxx),dot(dF,.33.xxx),dot(dD,.33.xxx),dot(dR,.33.xxx))*1.6; float2 h2=float2(dot(dO,.33.xxx),dot(dV,.33.xxx))*1.6;
float4 w=float4(wG,wF,wD,wR); float2 v=float2(wO,wV); w=w*(0.35+h)+w*w; v=v*(0.35+h2)+v*v; float m=max(max(max(w.x,w.y),max(w.z,w.w)),max(v.x,v.y))-0.24;
w=max(w-m,0); v=max(v-m,0); float s=dot(w,1.0.xxxx)+v.x+v.y+1e-4; return v/s;''',
              {**{f'd{k}': D[n] for k, n in zip('GFDROV', names)}, **{f'w{k}': W[n] for k, n in zip('GFDROV', names)}}, 'float2', 'wB')
mpw = g.node(unreal.MaterialExpressionCollectionParameter, collection=mpc)
mpw.set_editor_property('parameter_name', 'Wet')
col = g.custom('''float3 gT=lerp(TA,TB,saturate(M1.r*1.7-0.35)); float3 cg=G*gT*lerp(0.80,1.18,M2.r);
float3 c=cg*wA4.x+F*TF*wA4.y+Dd*TD*wA4.z+R*TR*wA4.w+O*TO*wB2.x+V*TV*wB2.y; c*=lerp(0.80,1.16,M1.r)*lerp(0.90,1.08,M2.g); return saturate(c*lerp(1,0.55,Wet*(1-wA4.x*0.4)));''',
               {'G': D['Grass'], 'F': D['Forest'], 'Dd': D['Dirt'], 'R': D['Rock'], 'O': D['Road'], 'V': D['Gravel'], 'wA4': wa, 'wB2': wb, 'M1': (macro, 'RGB'), 'M2': (macro2, 'RGB'), 'Wet': mpw,
                'TA': g.vector('GrassTintA', (.140, .205, .070, 1)), 'TB': g.vector('GrassTintB', (.190, .222, .086, 1)), 'TF': g.vector('ForestTint', (.46, .49, .30, 1)), 'TD': g.vector('DirtTint', (.46, .45, .42, 1)),
                'TR': g.vector('RockTint', (.78, .78, .76, 1)), 'TO': g.vector('RoadTint', (.72, .73, .76, 1)), 'TV': g.vector('GravelTint', (.72, .66, .58, 1))}, 'float3', 'color')
nrm = g.custom('float3 n=G*wA4.x+F*wA4.y+Dd*wA4.z+R*wA4.w+O*wB2.x+V*wB2.y; n.xy*=lerp(1.15,0.55,Far); return normalize(n+float3(0,0,0.001));',
               {'G': N['Grass'], 'F': N['Forest'], 'Dd': N['Dirt'], 'R': N['Rock'], 'O': N['Road'], 'V': N['Gravel'], 'wA4': wa, 'wB2': wb, 'Far': far}, 'float3', 'normal')
arm = g.custom('float3 a=G*wA4.x+F*wA4.y+Dd*wA4.z+R*wA4.w+O*wB2.x+V*wB2.y; float p=saturate((M.r-0.52)*6)*Wet*(1-wA4.x)*(1-wA4.w); float r=lerp(max(a.g,0.62),0.42,Wet*0.7); return float2(a.r,lerp(r,0.05,p));',
               {'G': A['Grass'], 'F': A['Forest'], 'Dd': A['Dirt'], 'R': A['Rock'], 'O': A['Road'], 'V': A['Gravel'], 'wA4': wa, 'wB2': wb, 'Wet': mpw, 'M': (macro2, 'RGB')}, 'float2', 'arm')
g.out('BASE_COLOR', col)
g.out('NORMAL', nrm)
g.out('AMBIENT_OCCLUSION', g.custom('return V.x;', {'V': arm}, 'float1', 'x'))
g.out('ROUGHNESS', g.custom('return V.y;', {'V': arm}, 'float1', 'y'))
g.out('SPECULAR', g.const(.35))
g.out('OPACITY_MASK', g.node(unreal.MaterialExpressionLandscapeVisibilityMask))
# grass spawning (assets appear once the nature models are imported)
types = [('GT_Meadow', 'Grass'), ('GT_Forest', 'Forest'), ('GT_Dry', 'Dirt')]
have = [(t, l) for t, l in types if EAL.does_asset_exist('/Game/Landscape/' + t)]
if have:
    go = g.node(unreal.MaterialExpressionLandscapeGrassOutput)
    arr = []
    for t, l in have:
        i = unreal.GrassInput()
        i.set_editor_property('name', t)
        i.set_editor_property('grass_type', EAL.load_asset('/Game/Landscape/' + t))
        arr.append(i)
    go.set_editor_property('grass_types', arr)
    for t, l in have:
        ws = g.node(unreal.MaterialExpressionLandscapeLayerSample, parameter_name=l)
        k = {'Grass': 'return saturate((W-0.45)*2.0);', 'Forest': 'return saturate((W-0.35)*1.8);', 'Dirt': 'return saturate((W-0.3)*0.9)*step(W,0.92);'}[l]
        g.link(g.custom(k, {'W': ws}, 'float1', 'gw'), go, t)
g.done()
log('landscape material done, grass types', [t for t, _ in have])
