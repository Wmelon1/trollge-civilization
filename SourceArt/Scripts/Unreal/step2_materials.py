"""Master materials + every material instance the Blender models bind to by slot name."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ue_common import *
S = '/Game/Textures/Surfaces/T_'
GEN = '/Game/Textures/Generated/T_'
NOISE, NOISEN = '/Game/Textures/Generated/T_NoisePack_M', '/Game/Textures/Generated/T_NoisePack_N'
M = '/Game/Materials/'
ALLUSE = ('instanced_static_meshes', 'nanite', 'skeletal_mesh', 'static_lighting')
BM, SM = unreal.BlendMode, unreal.MaterialShadingModel
only = [a for a in os.environ.get('TC_ONLY', '').split(',') if a]


def usage(m, names):
    for u in names:
        try:
            m.set_editor_property('used_with_' + u, True)
        except Exception as e:
            log('usage?', u, e)


# ---------------------------------------------------------------- global parameters driven by the game every frame
mpc = ensure_asset(M + 'MPC_World', unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
have = {str(p.get_editor_property('parameter_name')) for p in mpc.get_editor_property('scalar_parameters')}
sp = list(mpc.get_editor_property('scalar_parameters'))
for n, v in (('Power', 1.0), ('Night', 0.0), ('Wet', 0.0), ('Wind', 1.0), ('Alarm', 0.0), ('Snow', 0.0)):
    if n not in have:
        p = unreal.CollectionScalarParameter()
        p.set_editor_property('parameter_name', n)
        p.set_editor_property('default_value', v)
        sp.append(p)
mpc.set_editor_property('scalar_parameters', sp)
EAL.save_loaded_asset(mpc, False)


def world(g, name):
    n = g.node(unreal.MaterialExpressionCollectionParameter, collection=mpc)
    n.set_editor_property('parameter_name', name)
    return n


# ---------------------------------------------------------------- M_Surface: every solid thing in the game
def surface():
    g = Graph(M + 'M_Surface')
    usage(g.m, ALLUSE)
    uv = g.node(unreal.MaterialExpressionTextureCoordinate)
    til = g.scalar('Tiling', 1)
    uvs = g.custom('return UV*T;', {'UV': uv, 'T': til}, 'float2', 'uv')
    nuv = g.custom('return UV*T;', {'UV': uv, 'T': g.scalar('NoiseTiling', .45)}, 'float2', 'nuv')
    D = g.tex('BaseTex', S + 'painted_plaster_wall_D', uvs)
    N = g.tex('NormalTex', S + 'painted_plaster_wall_N', uvs, 'normal')
    A = g.tex('ARMTex', S + 'painted_plaster_wall_ARM', uvs, 'masks')
    NZ = g.tex('NoiseTex', NOISE, nuv, 'masks')
    duv = g.custom('return UV*T;', {'UV': uv, 'T': g.scalar('DetailTiling', 3)}, 'float2', 'duv')
    DM = g.tex('DetailTex', GEN + 'Grain_M', duv, 'masks')
    DN = g.tex('DetailNormal', GEN + 'Grain_N', duv, 'normal')
    vc = g.node(unreal.MaterialExpressionVertexColor)
    chip = g.custom('return saturate(smoothstep(0.30,0.62, D.r*(0.42+VC.g*1.5)+VC.g*0.12)*Amt);', {'D': (DM, 'RGB'), 'VC': (vc, ''), 'Amt': g.scalar('Chips', 0)}, 'float1', 'chip')
    wear = g.custom('float n=NZ.r*0.65+NZ.b*0.35; return smoothstep(0.30,0.62, VC.g*Amt*(0.45+n));', {'VC': (vc, ''), 'NZ': (NZ, 'RGB'), 'Amt': g.scalar('Wear', 0)}, 'float1', 'wear')
    dirt = g.custom('float n=NZ.r; float g=smoothstep(0.55,0.80,n)*0.35+(1-VC.r)*1.1*(0.55+n*0.9); return saturate(g*Amt);', {'VC': (vc, ''), 'NZ': (NZ, 'RGB'), 'Amt': g.scalar('Dirt', .35)}, 'float1', 'dirt')
    col = g.custom('''float l=dot(D,float3(.299,.587,.114));
float3 b=lerp(l.xxx,D,1-Desat);
b=lerp(b, lerp(1.0.xxx, l/max(Mean,0.02), Detail), Flat)*Tint*Bright;
b*=1+(VC.b-0.5)*Var;
b*=1+(DTx.r-0.5)*DTone; b=lerp(b,b*1.45+0.02,DTx.g*Scr*0.7); b=lerp(b,b*DirtC*0.9,smoothstep(0.45,0.95,DTx.b)*Strk);
b=lerp(b,b*DirtC,dirt);
b=lerp(b,ChipC,chip); b=lerp(b,WearC,wear);
return saturate(b*lerp(1,0.62,Wet*Out));''', {'D': (D, 'RGB'), 'Desat': g.scalar('Desaturate', 0), 'Flat': g.scalar('FlatColor', 0), 'Detail': g.scalar('FlatDetail', .5), 'Mean': g.scalar('TexMean', .5),
        'Tint': g.vector('Tint', (1, 1, 1, 1)), 'Bright': g.scalar('Brightness', 1), 'VC': (vc, ''), 'Var': g.scalar('Variation', .12), 'DirtC': g.vector('DirtColor', (.32, .27, .21, 1)), 'dirt': dirt, 'DTx': (DM, 'RGB'), 'DTone': g.scalar('DetailTone', .06), 'Scr': g.scalar('Scratches', .1), 'Strk': g.scalar('Streaks', .1), 'chip': chip, 'ChipC': g.vector('ChipColor', (.21, .20, .19, 1)),
        'WearC': g.vector('WearColor', (.52, .52, .54, 1)), 'wear': wear, 'Wet': world(g, 'Wet'), 'Out': g.scalar('Outdoor', 0)}, 'float3', 'color')
    rma = g.custom('''float r=saturate(A.g*RMul+RAdd); float m=saturate(A.b*MMul+MAdd);
r=saturate(r+(NZ.r-0.5)*RVar+(DTx.r-0.5)*DR+DTx.g*DR*0.35+DTx.b*DR*0.25); r=lerp(r,0.66,chip); m=lerp(m,0.55,chip*0.6); r=lerp(r,max(r,0.82),dirt*0.8); m=lerp(m,m*0.4,dirt);
r=lerp(r,0.34,wear*WM); m=lerp(m,1,wear*WM);
r=lerp(r,r*0.35,Wet*Out*0.8);
return float3(r,m,A.r*lerp(1,VC.r,0.85));''', {'A': (A, 'RGB'), 'RMul': g.scalar('RoughMul', 1), 'RAdd': g.scalar('RoughAdd', 0), 'MMul': g.scalar('MetalMul', 1), 'MAdd': g.scalar('MetalAdd', 0), 'NZ': (NZ, 'RGB'),
        'RVar': g.scalar('RoughVar', .12), 'DTx': (DM, 'RGB'), 'DR': g.scalar('DetailRough', .10), 'chip': chip, 'dirt': dirt, 'wear': wear, 'WM': g.scalar('WearMetal', 1), 'Wet': world(g, 'Wet'), 'Out': g.scalar('OutdoorR', 0), 'VC': (vc, '')}, 'float3', 'rma')
    nrm = g.custom('float3 n=N; n.xy=n.xy*Str+DNm.xy*DStr; return normalize(n);', {'N': (N, 'RGB'), 'Str': g.scalar('NormalStrength', 1), 'DNm': (DN, 'RGB'), 'DStr': g.scalar('DetailNormalStrength', .15)}, 'float3', 'nrm')
    split = lambda ch: g.custom(f'return V.{ch};', {'V': rma}, 'float1', ch)
    g.out('BASE_COLOR', col)
    g.out('ROUGHNESS', split('x'))
    g.out('METALLIC', split('y'))
    g.out('AMBIENT_OCCLUSION', split('z'))
    g.out('NORMAL', nrm)
    # damage flash / hologram selection, 0 unless the game drives it
    g.out('EMISSIVE_COLOR', g.custom('return C*A;', {'C': g.vector('GlowColor', (1, .25, .1, 1)), 'A': g.scalar('Glow', 0)}, 'float3', 'glow'))
    return g.done()


def simple_masters():
    out = {}
    g = Graph(M + 'M_Emissive')
    usage(g.m, ALLUSE)
    c = g.vector('Color', (1, .9, .75, 1))
    e = g.custom('''float p=lerp(1,Power,UsePower); float al=Alarm*UseAlarm; float bl=0.5+0.5*sin(Time*7.0);
float fl=1; if(Blink>0) fl=step(0.5,frac(Time*Blink));
float3 c=lerp(C,float3(1,0.04,0.02)*bl,al*0.85); return c*S*p*fl;''', {'C': c, 'S': g.scalar('Strength', 6), 'Power': world(g, 'Power'), 'UsePower': g.scalar('UsePower', 1), 'Alarm': world(g, 'Alarm'),
        'UseAlarm': g.scalar('UseAlarm', 0), 'Blink': g.scalar('Blink', 0), 'Time': g.node(unreal.MaterialExpressionTime)}, 'float3', 'emit')
    g.out('EMISSIVE_COLOR', e)
    g.out('BASE_COLOR', g.custom('return C*0.5;', {'C': c}, 'float3', 'b'))
    g.out('ROUGHNESS', g.const(.35))
    out['Emissive'] = g.done()

    g = Graph(M + 'M_Glass', blend_mode=BM.BLEND_TRANSLUCENT, translucency_lighting_mode=unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING, two_sided=False)
    usage(g.m, ('instanced_static_meshes', 'static_lighting'))
    f = g.node(unreal.MaterialExpressionFresnel, exponent=4.0, base_reflect_fraction=.04)
    guv = g.node(unreal.MaterialExpressionTextureCoordinate)
    sm_ = g.tex('Smudge', GEN + 'Metal_M', g.custom('return UV*0.8;', {'UV': guv}, 'float2', 'g'), 'masks')
    g.out('BASE_COLOR', g.custom('return T+smoothstep(0.55,0.9,S.b)*0.05+S.g*0.03;', {'T': g.vector('Tint', (.08, .12, .13, 1)), 'S': (sm_, 'RGB')}, 'float3', 'gc'))
    g.out('ROUGHNESS', g.custom('return R+smoothstep(0.45,0.85,S.b)*0.16+S.g*0.12;', {'R': g.scalar('Roughness', .03), 'S': (sm_, 'RGB')}, 'float1', 'gr'))
    g.out('METALLIC', g.const(0))
    g.out('SPECULAR', g.const(.9))
    g.out('OPACITY', g.custom('return saturate(lerp(O,0.75,F));', {'O': g.scalar('Opacity', .22), 'F': f}, 'float1', 'op'))
    out['Glass'] = g.done()

    g = Graph(M + 'M_Screen')
    usage(g.m, ALLUSE)
    uv = g.node(unreal.MaterialExpressionTextureCoordinate)
    t = g.tex('ScreenTex', GEN + 'Screens_D', uv, 'color', shared=False)
    e = g.custom('''float2 l=frac(UV*4); float sl=0.86+0.14*sin(l.y*1500); float roll=smoothstep(0.03,0.0,abs(frac(l.y+Time*0.11)-0.5))*0.10; float fl=0.97+0.03*sin(Time*37+UV.x*40);
float2 q=l*2-1; float vig=1-0.28*dot(q,q)*0.5; return (T*T*0.55+T*0.75+roll*C*0.25)*S*sl*fl*vig*P;''', {'UV': uv, 'T': (t, 'RGB'), 'Time': g.node(unreal.MaterialExpressionTime), 'C': g.vector('Color', (.1, .75, .9, 1)), 'S': g.scalar('Strength', 3.4), 'P': world(g, 'Power')}, 'float3', 'screen')
    g.out('EMISSIVE_COLOR', e)
    g.out('BASE_COLOR', g.vector('Base', (.01, .012, .014, 1)))
    g.out('ROUGHNESS', g.const(.12))
    out['Screen'] = g.done()

    g = Graph(M + 'M_Foliage', two_sided=True, shading_model=SM.MSM_TWO_SIDED_FOLIAGE)
    usage(g.m, ALLUSE)
    vc = g.node(unreal.MaterialExpressionVertexColor)
    rnd = g.node(unreal.MaterialExpressionPerInstanceRandom)
    luv = g.node(unreal.MaterialExpressionTextureCoordinate)
    lm = g.tex('LeafTex', GEN + 'Leaf_M', luv, 'masks')
    ln = g.tex('LeafNormal', GEN + 'Leaf_N', luv, 'normal')
    c = g.custom('float3 a=lerp(A,B,saturate(VC.b*0.75+R*0.35)); a*=lerp(0.45,1,VC.r)*(0.74+0.52*L.g); a=lerp(a,a*1.55+float3(0.012,0.018,0.0),L.r*VeinAmt); a=lerp(a,DryC,saturate(Dry*saturate(R*1.6-0.2)+L.b*EdgeDry)); return a;', {'L': (lm, 'RGB'), 'VeinAmt': g.scalar('Veins', .55), 'EdgeDry': g.scalar('EdgeDry', .35), 'A': g.vector('ColorA', (.05, .10, .03, 1)), 'B': g.vector('ColorB', (.12, .20, .05, 1)), 'VC': (vc, ''), 'R': rnd, 'DryC': g.vector('DryColor', (.30, .22, .09, 1)), 'Dry': g.scalar('Dry', .2)}, 'float3', 'leaf')
    g.out('BASE_COLOR', c)
    g.out('SUBSURFACE_COLOR', g.custom('return C*S;', {'C': c, 'S': g.scalar('Transmission', .7)}, 'float3', 'sss'))
    g.out('ROUGHNESS', g.custom('return R-L.r*0.10+(L.g-0.5)*0.2;', {'R': g.scalar('Roughness', .70), 'L': (lm, 'RGB')}, 'float1', 'lr'))
    g.out('NORMAL', g.custom('return normalize(float3(N.xy*0.8,N.z));', {'N': (ln, 'RGB')}, 'float3', 'lnn'))
    g.out('SPECULAR', g.const(.28))
    wp = g.node(unreal.MaterialExpressionWorldPosition)
    lp = g.node(unreal.MaterialExpressionLocalPosition)
    w = g.custom('''float h=saturate(L.z/H); float s=h*h*Amt*Wind; float2 p=float2(W.xy)*0.0011;
float g=sin(Time*1.1+p.x*3+p.y*2)*0.6+sin(Time*2.3+p.x*7-p.y*5)*0.3; float fl=sin(Time*6.5+W.x*0.05+W.y*0.043+W.z*0.03)*Flut*Wind;
return float3((g+0.35)*s,(g*0.5)*s,fl);''', {'W': wp, 'L': lp, 'H': g.scalar('Height', 100), 'Amt': g.scalar('Sway', 6), 'Flut': g.scalar('Flutter', .6), 'Wind': world(g, 'Wind'), 'Time': g.node(unreal.MaterialExpressionTime)}, 'float3', 'wind')
    g.out('WORLD_POSITION_OFFSET', w)
    out['Foliage'] = g.done()

    g = Graph(M + 'M_Label')
    usage(g.m, ALLUSE)
    luv = g.node(unreal.MaterialExpressionTextureCoordinate)
    lt = g.tex('LabelTex', GEN + 'Labels_D', luv, 'color', shared=False)
    lw = g.tex('Wear', GEN + 'Grain_M', g.custom('return UV*3.0;', {'UV': luv}, 'float2', 'w'), 'masks')
    g.out('BASE_COLOR', g.custom('return T*(0.90+0.12*W.r)*(1-W.g*0.18);', {'T': (lt, 'RGB'), 'W': (lw, 'RGB')}, 'float3', 'lab'))
    g.out('ROUGHNESS', g.custom('return 0.52+W.r*0.2;', {'W': (lw, 'RGB')}, 'float1', 'lr'))
    out['Label'] = g.done()

    # translucent build preview
    g = Graph(M + 'M_Ghost', blend_mode=BM.BLEND_TRANSLUCENT, shading_model=SM.MSM_UNLIT, two_sided=False)
    usage(g.m, ('instanced_static_meshes', 'skeletal_mesh'))
    f = g.node(unreal.MaterialExpressionFresnel, exponent=2.2, base_reflect_fraction=.1)
    wp = g.node(unreal.MaterialExpressionWorldPosition)
    c = g.vector('Color', (.1, .8, 1, 1))
    g.out('EMISSIVE_COLOR', g.custom('return C*(0.35+F*2.5+step(0.93,frac(W.z/12-T*0.8))*0.6)*lerp(3.6,1,Nt);', {'C': c, 'F': f, 'W': wp, 'T': g.node(unreal.MaterialExpressionTime), 'Nt': world(g, 'Night')}, 'float3', 'e'))
    g.out('OPACITY', g.custom('return saturate(0.22+F*0.6);', {'F': f}, 'float1', 'o'))
    out['Ghost'] = g.done()

    # additive + smoke sprites: per instance data = colour rgb, alpha, seed, shape
    for nm, blend in (('M_FXAdd', BM.BLEND_ADDITIVE), ('M_FXSmoke', BM.BLEND_TRANSLUCENT)):
        add = nm == 'M_FXAdd'
        g = Graph(M + nm, blend_mode=blend, shading_model=SM.MSM_UNLIT, two_sided=True, disable_depth_test=False)
        usage(g.m, ('instanced_static_meshes',))
        uv = g.node(unreal.MaterialExpressionTextureCoordinate)
        pid = [g.node(unreal.MaterialExpressionPerInstanceCustomData, data_index=i, const_default_value=d) for i, d in enumerate((1, .6, .2, 1, 0, 0))]
        nuv = g.custom('return UV*0.45+float2(S*3.17,S*1.71+T*0.02);', {'UV': uv, 'S': pid[4], 'T': g.node(unreal.MaterialExpressionTime)}, 'float2', 'nuv')
        nz = g.tex('Noise', NOISE, nuv, 'masks')
        a = g.custom('''float2 p=UV*2-1; float r=length(p); float a;
if(Sh<0.5) a=pow(saturate(1-r),2.0);
else if(Sh<1.5) a=saturate(1-abs(p.y))*saturate(1-pow(abs(p.x),6.0)); 
else if(Sh<2.5){ float n=N.r*0.7+N.g*0.3; a=smoothstep(0.0,0.55,(1-r)*1.25-(1-n)*0.75); }
else if(Sh<3.5) a=smoothstep(0.12,0.0,abs(r-0.82))*0.9;
else { float an=atan2(p.y,p.x); a=pow(saturate(1-r),1.5)*(0.35+0.65*pow(abs(sin(an*3.0+S*5.0)),4.0)); }
return saturate(a*A);''', {'UV': uv, 'Sh': pid[5], 'N': (nz, 'RGB'), 'A': pid[3], 'S': pid[4]}, 'float1', 'shape')
        if add:
            g.out('EMISSIVE_COLOR', g.custom('return float3(R,G,B)*A*lerp(3.6,1,Nt);', {'R': pid[0], 'G': pid[1], 'B': pid[2], 'A': a, 'Nt': world(g, 'Night')}, 'float3', 'c'))
        else:
            df = g.node(unreal.MaterialExpressionDepthFade, fade_distance_default=60.0)
            g.link(a, df, 'Opacity')
            nv = world(g, 'Night')
            g.out('EMISSIVE_COLOR', g.custom('return float3(R,G,B)*lerp(3.8,0.10,Nt)*(0.65+N.r*0.7);', {'R': pid[0], 'G': pid[1], 'B': pid[2], 'Nt': nv, 'N': (nz, 'RGB')}, 'float3', 'c'))
            g.out('OPACITY', df)
        out[nm] = g.done()
    return out


# ---------------------------------------------------------------- Trollge: flat white skin, wet black ink, true contour shell
def trollge():
    pid = lambda g, i: g.node(unreal.MaterialExpressionPerInstanceCustomData, data_index=i, const_default_value=0.0)
    fx = '''float3 e=float3(0,0,0); e+=Flash*float3(1.0,0.10,0.05)*3.0; float fl=0.6+0.4*sin(Time*23+Pos.z*0.09)*sin(Time*17+Pos.x*0.05);
e+=saturate(Burn)*float3(1.0,0.28,0.04)*12.0*fl*(0.25+Rim); e+=saturate(Freeze)*float3(0.10,0.42,0.75)*(0.15+Rim*1.4);'''
    res = {}
    g = Graph(M + 'M_TrollFace')
    usage(g.m, ALLUSE)
    uv = g.node(unreal.MaterialExpressionTextureCoordinate)
    t = g.tex('FaceTex', '/Game/Textures/Trollge/T_TrollFace_p1', uv, 'masks', shared=False)
    vc = g.node(unreal.MaterialExpressionVertexColor)
    nz = g.tex('Noise', NOISE, g.custom('return UV*2.5;', {'UV': uv}, 'float2', 'n'), 'masks')
    mk = g.custom('return lerp(T.r,T.g,VC.b);', {'T': (t, 'RGB'), 'VC': (vc, '')}, 'float1', 'mask')
    fr = g.node(unreal.MaterialExpressionFresnel, exponent=3.0, base_reflect_fraction=.03)
    fz = pid(g, 3)
    g.out('BASE_COLOR', g.custom('float3 s=Skin*(0.90+0.14*N.r)*lerp(0.55,1,VC.r); float3 c=lerp(float3(0.004,0.004,0.005),s,M); return lerp(c,float3(0.45,0.70,0.85),saturate(F)*0.55);', {'Skin': g.vector('Skin', (.80, .80, .775, 1)), 'N': (nz, 'RGB'), 'VC': (vc, ''), 'M': mk, 'F': fz}, 'float3', 'c'))
    g.out('ROUGHNESS', g.custom('return lerp(0.22+N.b*0.14,0.58+N.r*0.14,M);', {'N': (nz, 'RGB'), 'M': mk}, 'float1', 'r'))
    g.out('EMISSIVE_COLOR', g.custom(fx + ' e+=M*Glow*float3(0.95,0.97,1.0)*(0.05+0.95*Night)*GlowAmt*(1-VC.b); return e;', {'Flash': pid(g, 0), 'Burn': pid(g, 1), 'Glow': pid(g, 2), 'Freeze': fz, 'M': mk, 'Rim': fr, 'VC': (vc, ''), 'Night': world(g, 'Night'),
        'GlowAmt': g.scalar('GlowAmount', .5), 'Time': g.node(unreal.MaterialExpressionTime), 'Pos': g.node(unreal.MaterialExpressionWorldPosition)}, 'float3', 'e'))
    res['face'] = g.done()
    g = Graph(M + 'M_TrollInk')
    usage(g.m, ALLUSE)
    uv = g.node(unreal.MaterialExpressionTextureCoordinate)
    nz = g.tex('Noise', NOISE, g.custom('return UV*3.0;', {'UV': uv}, 'float2', 'n'), 'masks')
    nn = g.tex('NoiseN', NOISEN, g.custom('return UV*4.0;', {'UV': uv}, 'float2', 'n'), 'normal')
    fr = g.node(unreal.MaterialExpressionFresnel, exponent=3.0, base_reflect_fraction=.03)
    fz = pid(g, 3)
    g.out('BASE_COLOR', g.custom('return lerp(float3(0.0045,0.0045,0.0055),float3(0.35,0.62,0.80),saturate(F)*0.6);', {'F': fz}, 'float3', 'c'))
    g.out('ROUGHNESS', g.custom('return 0.16+N.r*0.26;', {'N': (nz, 'RGB')}, 'float1', 'r'))
    g.out('NORMAL', g.custom('return normalize(float3(N.xy*0.55,N.z));', {'N': (nn, 'RGB')}, 'float3', 'n'))
    g.out('EMISSIVE_COLOR', g.custom(fx + ' e+=Fringe*pow(Rim,3.0)*(float3(1.0,0.42,0.06)*saturate(sin(Pos.z*0.02+Time*0.7))+float3(0.05,0.30,1.0)*saturate(-sin(Pos.z*0.02+Time*0.7))); return e;', {'Flash': pid(g, 0), 'Burn': pid(g, 1), 'Freeze': fz, 'Rim': fr, 'Fringe': g.scalar('Fringe', 0),
        'Time': g.node(unreal.MaterialExpressionTime), 'Pos': g.node(unreal.MaterialExpressionWorldPosition)}, 'float3', 'e'))
    res['ink'] = g.done()
    g = Graph(M + 'M_TrollOutline', shading_model=SM.MSM_UNLIT, two_sided=False)
    usage(g.m, ALLUSE)
    g.out('EMISSIVE_COLOR', g.vector('Color', (0, 0, 0, 1)))
    res['outline'] = g.done()
    for k in ('p1', 'p2', 'p3', 'p4'):
        instance(M + f'MI_TrollFace_{k}', res['face'], {'GlowAmount': {'p1': 0, 'p2': .55, 'p3': .06, 'p4': 2.4}[k]}, None, {'FaceTex': f'/Game/Textures/Trollge/T_TrollFace_{k}'})
    instance(M + 'MI_Ink', res['ink'])
    instance(M + 'MI_InkP4', res['ink'], {'Fringe': .35})
    instance(M + 'MI_Outline', res['outline'])


def people():
    """Skin with subsurface scattering, flushed lips/cheeks and stubble from vertex colour; anisotropic-looking hair."""
    g = Graph(M + 'M_Skin', shading_model=SM.MSM_SUBSURFACE_PROFILE)
    usage(g.m, ALLUSE)
    uv = g.node(unreal.MaterialExpressionTextureCoordinate)
    vc = g.node(unreal.MaterialExpressionVertexColor)
    suv = g.custom('return UV*9.0;', {'UV': uv}, 'float2', 'n')
    nz = g.tex('Pores', GEN + 'SkinDetail_M', suv, 'masks')
    nn = g.tex('PoresN', GEN + 'SkinDetail_N', suv, 'normal')
    g.out('BASE_COLOR', g.custom('''float3 c=Tone*(0.88+0.22*N.r)*(1-N.g*0.10); c=lerp(c,c*float3(0.72,0.52,0.42),N.b*Frk); c=lerp(c,c*float3(1.02,0.62,0.56),saturate(VC.g)*0.85); c=lerp(c,HairC*0.6+c*0.25,saturate(VC.b*Stub)*(0.45+0.55*N.g)); c*=lerp(0.62,1,VC.r); return c;''',
        {'Tone': g.vector('Tone', (.58, .34, .235, 1)), 'N': (nz, 'RGB'), 'VC': (vc, ''), 'HairC': g.vector('HairColor', (.045, .028, .018, 1)), 'Stub': g.scalar('Stubble', .6), 'Frk': g.scalar('Freckles', .0)}, 'float3', 'skin'))
    g.out('ROUGHNESS', g.custom('return 0.40+N.r*0.14+N.g*0.10-VC.g*0.10;', {'N': (nz, 'RGB'), 'VC': (vc, '')}, 'float1', 'r'))
    g.out('SPECULAR', g.const(.42))
    g.out('NORMAL', g.custom('return normalize(float3(N.xy*0.55,N.z));', {'N': (nn, 'RGB')}, 'float3', 'nn'))
    g.out('OPACITY', g.const(.55))
    instance(M + 'MI_Skin', g.done())
    g = Graph(M + 'M_Hair')
    usage(g.m, ALLUSE)
    uv = g.node(unreal.MaterialExpressionTextureCoordinate)
    vc = g.node(unreal.MaterialExpressionVertexColor)
    huv = g.custom('return UV*float2(3.4,2.2);', {'UV': uv}, 'float2', 'n')
    nz = g.tex('Strands', GEN + 'HairStrands_M', huv, 'masks')
    hn = g.tex('StrandsN', GEN + 'HairStrands_N', huv, 'normal')
    g.out('NORMAL', g.custom('return normalize(float3(N.xy*0.85,N.z));', {'N': (hn, 'RGB')}, 'float3', 'hn'))
    g.out('BASE_COLOR', g.custom('return C*(0.45+1.05*N.r)*(1-N.g*0.55)*lerp(0.35,1,VC.r);', {'C': g.vector('HairColor', (.045, .028, .018, 1)), 'N': (nz, 'RGB'), 'VC': (vc, '')}, 'float3', 'hair'))
    g.out('ROUGHNESS', g.custom('return 0.32+N.g*0.30+N.b*0.08;', {'N': (nz, 'RGB')}, 'float1', 'r'))
    g.out('SPECULAR', g.const(.55))
    instance(M + 'MI_Hair', g.done())


# ---------------------------------------------------------------- instance table: slot name -> look
P = lambda n: {'BaseTex': S + n + '_D', 'NormalTex': S + n + '_N', 'ARMTex': S + n + '_ARM'}
def paint(tint, rough=.42, tex='blue_metal_plate', wear=.8, dirt=.45, **k):
    return (tex, dict(FlatColor=1, FlatDetail=.35, TexMean=.07, RoughMul=.35, RoughAdd=rough - .1, MetalMul=0, MetalAdd=.05, Wear=wear, Dirt=dirt, Tiling=.5, NormalStrength=.5, Outdoor=1, OutdoorR=1, _det='Paint', DetailTiling=.85, Chips=.95, Scratches=.55, Streaks=.55, DetailRough=.22, DetailTone=0, DetailNormalStrength=.75, **k), tint)
def plastic(tint, rough=.45, **k):
    return ('painted_plaster_wall', dict(FlatColor=1, FlatDetail=.12, TexMean=.62, RoughMul=.2, RoughAdd=rough - .12, MetalMul=0, Wear=0, Dirt=.18, Tiling=1.5, NormalStrength=.18, RoughVar=.08, **{**dict(_det='Grain', DetailTiling=5, Scratches=.35, Streaks=.22, DetailRough=.24, DetailTone=.10, DetailNormalStrength=.42), **k}), tint)
def cloth(tint, tex='rough_linen', tiling=6, mean=.45, **k):
    return (tex, dict(FlatColor=1, FlatDetail=.85, TexMean=mean, RoughMul=.4, RoughAdd=.52, MetalMul=0, Wear=0, Dirt=.22, Tiling=tiling, NormalStrength=1.0, **k), tint)
def metal(tint, rough, tex='blue_metal_plate', **k):
    d = dict(FlatColor=1, FlatDetail=.25, TexMean=.07, RoughMul=.3, RoughAdd=rough - .08, MetalMul=0, MetalAdd=1, Wear=.45, WearMetal=1, Dirt=.35, Tiling=1, NormalStrength=.45, _det='Metal', DetailTiling=2.2, Scratches=.55, Streaks=.12, DetailRough=.34, DetailTone=.26, DetailNormalStrength=.55)
    d.update(k)
    return (tex, d, tint)
W = (1, 1, 1)
TABLE = {
    'Concrete': ('concrete_floor_worn_001', dict(Tiling=.4, Brightness=1.25, Dirt=.4, Wear=.35, WearMetal=0, Outdoor=1, OutdoorR=1), W), 'ConcreteDark': ('concrete_layers_02', dict(Tiling=.33, Brightness=.62, Dirt=.6), W),
    'ConcreteWall': ('concrete_layers_02', dict(Tiling=.33, Brightness=.95, Dirt=.5, Outdoor=1), W), 'Plaster': ('painted_plaster_wall', dict(Tiling=.5, Brightness=1.12, Dirt=.22, NormalStrength=.6), (.96, .95, .92)),
    'PlasterAccent': ('painted_plaster_wall', dict(Tiling=.5, FlatColor=1, FlatDetail=.4, TexMean=.62, Dirt=.2, NormalStrength=.6), (.075, .19, .23)), 'ExteriorWall': ('grey_plaster', dict(Tiling=.4, Brightness=1.2, Dirt=.5, Outdoor=1), W),
    'Brick': ('red_brick_03', dict(Tiling=.55, Outdoor=1), W), 'Carpet': ('dirty_carpet', dict(Tiling=1.6, FlatColor=1, FlatDetail=.9, TexMean=.10, Dirt=.25), (.075, .095, .125)), 'CarpetB': ('dirty_carpet', dict(Tiling=1.6, FlatColor=1, FlatDetail=.9, TexMean=.10, Dirt=.25), (.13, .085, .06)),
    'Tile': ('granite_tile', dict(Tiling=.8, Brightness=1.7, RoughMul=.65, Dirt=.3), W), 'TileWhite': ('granite_tile', dict(Tiling=1.2, FlatColor=1, FlatDetail=.35, TexMean=.17, RoughMul=.5, Dirt=.3), (.72, .74, .74)), 'WoodFloor': ('laminate_floor_02', dict(Tiling=.55, RoughMul=.9, Dirt=.25), W),
    'Ceiling': ('CEIL', dict(Tiling=1.6667, RoughMul=0, RoughAdd=.92, MetalMul=0, Dirt=.15, Variation=.05), W), 'Wood': ('oak_veneer_01', dict(Tiling=.8, Brightness=1.0, Dirt=.18, Variation=.2), W), 'WoodDark': ('oak_veneer_01', dict(Tiling=.8, Brightness=.33, Dirt=.18, Variation=.2), (1, .82, .68)),
    'WoodPlanks': ('weathered_brown_planks', dict(Tiling=.6, Outdoor=1, Variation=.25), W), 'WoodWhite': plastic((.70, .69, .66), .42), 'Metal': metal((.52, .53, .55), .34), 'MetalDark': metal((.075, .08, .088), .42), 'MetalRust': ('rusty_metal_02', dict(Tiling=.6, Outdoor=1), W),
    'MetalPlate': ('metal_plate', dict(Tiling=.9, Brightness=1.5, Desaturate=.6, MetalAdd=.3, Outdoor=1), W), 'Corrugated': ('corrugated_iron_02', dict(Tiling=.5, Outdoor=1), W), 'Chrome': metal((.80, .80, .82), .13, Wear=0, Dirt=.12), 'Gunmetal': metal((.040, .043, .048), .50, Wear=.9, _det='Grain', DetailTiling=3.5, Scratches=.18, Streaks=.05, DetailRough=.22, DetailTone=.10, DetailNormalStrength=.20, NormalStrength=.05, MetalAdd=.85), 'Brass': metal((.72, .49, .19), .27, Wear=.2),
    'Copper': metal((.70, .33, .18), .32), 'Gold': metal((.90, .60, .18), .22), 'PaintWhite': paint((.68, .68, .66)), 'PaintBlack': paint((.016, .016, .018)), 'PaintOlive': paint((.098, .112, .052), .62), 'PaintTan': paint((.36, .285, .175), .62), 'PaintGrey': paint((.20, .21, .22), .5),
    'PaintRed': paint((.40, .022, .016)), 'PaintYellow': paint((.66, .38, .018)), 'PaintBlue': paint((.020, .085, .25)), 'PaintGreen': paint((.030, .155, .055)), 'PaintOrange': paint((.66, .14, .012)), 'PaintTeal': paint((.012, .19, .205)), 'PaintNavy': paint((.013, .022, .055)),
    'Camo': ('CAMO', dict(_det='Paint', DetailTiling=.85, Chips=.9, Scratches=.5, Streaks=.5, DetailRough=.2, DetailTone=0, DetailNormalStrength=.7, Tiling=.45, RoughMul=0, RoughAdd=.70, MetalMul=0, Wear=.7, Dirt=.45, Outdoor=1, OutdoorR=1, NormalStrength=.4), W), 'CamoCloth': ('CAMO', dict(Tiling=1.6, RoughMul=0, RoughAdd=.88, MetalMul=0, Dirt=.25), W), 'Plastic': plastic((.035, .035, .038)), 'PlasticGrey': plastic((.23, .24, .25)), 'PlasticWhite': plastic((.72, .72, .70), .38),
    'PlasticBeige': plastic((.50, .455, .365)), 'PlasticRed': plastic((.44, .018, .018), .33), 'PlasticBlue': plastic((.018, .11, .38), .33), 'PlasticGreen': plastic((.02, .23, .08), .38), 'Rubber': plastic((.013, .013, .014), .85, DetailTiling=7, DetailNormalStrength=.7, Streaks=.5, DetailTone=.3), 'Leather': ('brown_leather', dict(Tiling=1.8, Dirt=.2), W), 'LeatherBlack': ('brown_leather', dict(Tiling=1.8, FlatColor=1, FlatDetail=.5, TexMean=.06, Dirt=.15, RoughMul=.6, RoughAdd=.34), (.020, .018, .017)),
    'Fabric': cloth((.15, .19, .25)), 'FabricGrey': cloth((.17, .17, .18)), 'FabricOlive': cloth((.10, .108, .055)), 'FabricTan': cloth((.34, .275, .18)), 'FabricRed': cloth((.27, .03, .03)), 'FabricWhite': cloth((.70, .70, .68)), 'FabricBlue': cloth((.03, .075, .19)), 'FabricBlack': cloth((.018, .018, .02)), 'FabricGreen': cloth((.04, .13, .06)),
    'FabricHi': cloth((.80, .33, .015)), 'FabricTeal': cloth((.02, .15, .165)), 'Teeth': plastic((.72, .69, .60), .3),
    'Rope': ('rough_linen', dict(FlatColor=1, FlatDetail=.6, TexMean=.45, RoughMul=.4, RoughAdd=.55, MetalMul=0, Wear=0, Dirt=.2, Tiling=6, NormalStrength=.8, Outdoor=1), (.60, .44, .255)), 'RopeOrange': cloth((.62, .15, .025), Outdoor=1),
    'Burlap': ('hessian_230', dict(Tiling=2.2, Outdoor=1, Dirt=.4), W), 'Denim': ('denim_fabric', dict(Tiling=2.5, Brightness=.8), W), 'Suit': ('poly_wool_herringbone', dict(Tiling=5, Brightness=.55, Dirt=.05), W), 'SuitNavy': ('poly_wool_herringbone', dict(Tiling=5, FlatColor=1, FlatDetail=.8, TexMean=.2, Dirt=.05), (.022, .030, .060)), 'Jersey': ('cotton_jersey', dict(Tiling=3, FlatColor=1, FlatDetail=.9, TexMean=.4, Dirt=.12), (.30, .30, .31)),
    'Bark': ('pine_bark', dict(Tiling=.9, Outdoor=1, Dirt=.1), W), 'BarkDead': ('bark_willow', dict(Tiling=.9, Outdoor=1, Brightness=1.6, Desaturate=.5, Dirt=.1), W), 'Rock': ('rock_boulder_dry', dict(Tiling=.35, Outdoor=1, Brightness=.62, Dirt=.3, DirtColor=None), W), 'RockMoss': ('aerial_rocks_02', dict(Tiling=.22, Outdoor=1, Dirt=.2), W), 'Soil': ('dry_ground_rocks', dict(Tiling=.6, Outdoor=1, Brightness=.55), W),
    'Paper': plastic((.76, .75, .70), .9), 'Cardboard': plastic((.36, .235, .13), .9), 'Hazard': paint((.70, .43, .02)), 'Food': plastic((.55, .16, .05), .6), 'FoodGreen': plastic((.12, .34, .05), .6), 'Sign': plastic((.60, .60, .60), .5), 'SignGreen': plastic((.012, .16, .07), .4), 'Bone': plastic((.62, .56, .42), .7),
    'Solar': ('SOLAR', dict(Tiling=1, RoughMul=0, RoughAdd=.14, MetalMul=0, MetalAdd=.15, NormalStrength=0, Dirt=.25, Outdoor=1), W),
    'FurBlack': cloth((.020, .017, .016), 'rough_linen', 9), 'FurWhite': cloth((.74, .71, .66), 'rough_linen', 9), 'CatEye': plastic((.50, .56, .06), .10), 'CatNose': plastic((.42, .15, .14), .45),
    'PlasticYellow': plastic((.72, .44, .02), .22), 'PlasticPurple': plastic((.15, .035, .28), .22), 'PlasticOrange': plastic((.74, .19, .015), .22), 'PlasticMaroon': plastic((.20, .016, .025), .22), 'PlasticBlack': plastic((.012, .012, .013), .20),
    'Painting': ('PAINTING', dict(Tiling=1, RoughMul=0, RoughAdd=.44, MetalMul=0, Wear=0, Dirt=.12, Variation=0, NormalStrength=.35, _det='Grain', DetailTiling=6, DetailRough=.12, DetailNormalStrength=.35), W),
    'Eye': plastic((.80, .78, .74), .12), 'Iris': plastic((.05, .035, .02), .08), 'Lips': plastic((.42, .17, .14), .42),
}
SPECIAL = {'PAINTING': ('/Game/Textures/Generated/T_Painting_D', S + 'rough_linen_N'), 'CEIL': ('/Game/Textures/Generated/T_CeilingTile_D', '/Game/Textures/Generated/T_CeilingTile_N'), 'CAMO': ('/Game/Textures/Generated/T_Camo_D', S + 'rough_linen_N'), 'SOLAR': ('/Game/Textures/Generated/T_SolarCell_D', NOISEN)}
EMIT = {'EmitWhite': (1, .95, .86, 9), 'EmitWarm': (1, .70, .36, 9), 'EmitRed': (1, .05, .025, 14), 'EmitGreen': (.08, 1, .25, 9), 'EmitBlue': (.08, .42, 1, 14), 'EmitCyan': (.08, .85, 1, 12), 'EmitOrange': (1, .34, .04, 14), 'EmitPurple': (.52, .10, 1, 14)}
SCREEN = {'Screen': (.10, .70, .85, 1), 'ScreenMap': (.12, .90, .38, 2), 'ScreenCode': (.10, .85, .32, 0)}
LEAF = {'LeafPine': ((.022, .052, .020), (.052, .098, .036), .12), 'LeafGreen': ((.050, .102, .020), (.120, .190, .042), .25), 'LeafDry': ((.19, .125, .036), (.33, .235, .080), .5), 'LeafCrop': ((.045, .16, .022), (.11, .30, .05), 0), 'Grass': ((0.065, 0.110, 0.025), (0.156, 0.206, 0.056), .45),
        'GrassDry': ((0.300, 0.237, 0.100), (0.525, 0.425, 0.200), .3), 'Flower': ((.62, .42, .03), (.80, .62, .08), 0), 'FlowerWhite': ((.66, .62, .60), (.85, .83, .80), 0)}

if not only or 'surface' in only:
    ms = surface()
    log('surface master ok')
else:
    ms = EAL.load_asset(M + 'M_Surface')
sm = simple_masters() if not only or 'simple' in only else {k: EAL.load_asset(M + 'M_' + k) for k in ('Emissive', 'Glass', 'Screen', 'Foliage', 'Label')}
if not only or 'troll' in only:
    trollge()
if not only or 'people' in only:
    people()
for n, (tex, sc, tint) in TABLE.items():
    sc = dict(sc)
    vec = {'Tint': tint}
    if 'DirtColor' in sc:
        sc.pop('DirtColor')
        vec['DirtColor'] = (.62, .42, .36) if n == 'Skin' else (.42, .46, .30)
    det = sc.pop('_det', None)
    tx = {'BaseTex': SPECIAL[tex][0], 'NormalTex': SPECIAL[tex][1], 'ARMTex': S + 'painted_plaster_wall_ARM'} if tex in SPECIAL else P(tex)
    if det:
        tx.update({'DetailTex': GEN + det + '_M', 'DetailNormal': GEN + det + '_N'})
    instance(M + 'MI_' + n, ms, sc, vec, tx)
for n, (r, gg, b, s) in EMIT.items():
    instance(M + 'MI_' + n, sm['Emissive'], {'Strength': s, 'UseAlarm': 1 if n == 'EmitWhite' else 0}, {'Color': (r, gg, b)})
for n, (r, gg, b, md) in SCREEN.items():
    instance(M + 'MI_' + n, sm['Screen'], None, {'Color': (r, gg, b)})
instance(M + 'MI_Label', sm['Label'])
for n, (a, b, dry) in LEAF.items():
    instance(M + 'MI_' + n, sm['Foliage'], {'Veins': .35 if n in ('LeafPine', 'Grass', 'GrassDry') else .55, 'EdgeDry': 0 if n in ('LeafPine', 'Grass', 'GrassDry', 'Flower', 'FlowerWhite', 'LeafCrop') else .35, 'Dry': dry, 'Height': 60 if 'Grass' in n or 'Flower' in n else (120 if n == 'LeafCrop' else 900), 'Sway': 9 if 'Grass' in n or 'Flower' in n else 14}, {'ColorA': a, 'ColorB': b}, {'LeafTex': GEN + 'Blade_M'} if n in ('LeafPine', 'Grass', 'GrassDry') else None)
for n, tint, op in (('Glass', (.05, .08, .085), .18), ('GlassDark', (.010, .016, .018), .34), ('GlassSight', (.04, .06, .06), .05), ('GlassGreen', (.02, .30, .14), .35), ('GlassBlue', (.02, .16, .36), .35), ('Water', (.01, .05, .06), .8)):
    instance(M + 'MI_' + n, sm['Glass'], {'Opacity': op}, {'Tint': tint})
log('materials done', len(TABLE) + len(EMIT) + len(SCREEN) + len(LEAF) + 5)
