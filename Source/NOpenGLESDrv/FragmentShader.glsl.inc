R""(

// All highp, see VertexShader.glsl.inc. Desktop GLSL 120 has no precision statement.
#ifdef GL_ES
precision highp float;
precision highp sampler2D;
#endif

varying highp vec3 vPosition;
#ifdef SF_Texture0
varying highp vec2 vTexCoord0;
#endif
#ifdef SF_Texture1
varying highp vec2 vTexCoord1;
#endif
#ifdef SF_Texture2
varying highp vec2 vTexCoord2;
#endif
#ifdef SF_Texture3
varying highp vec2 vTexCoord3;
#endif
#ifdef SF_VtxColor
varying highp vec4 vVtxColor;
#endif
#ifdef SF_VtxFog
varying highp vec4 vVtxFog;
#endif

uniform highp float uBrightness;

#ifdef SF_Texture0
uniform highp sampler2D uTexture0;
#endif
#ifdef SF_Texture1
uniform highp sampler2D uTexture1;
#endif
#ifdef SF_Texture2
uniform highp sampler2D uTexture2;
#endif
#ifdef SF_Texture3
uniform highp sampler2D uTexture3;
#endif

#ifndef LIGHTMAP_OVERBRIGHT
#define LIGHTMAP_OVERBRIGHT 1.0
#endif

void main()
{
	highp vec4 Out = vec4(1.0);

#ifdef SF_Texture0
	highp vec4 Texel0 = texture2D(uTexture0, vTexCoord0);
	Out = Texel0;
#endif

#ifdef SF_AlphaTest
	if( Out.a < 0.5 )
		discard;
#endif

#ifdef SF_Texture1
	highp vec4 Texel1 = texture2D(uTexture1, vTexCoord1);
#ifdef SF_Lightmap
	Out.rgb *= Texel1.rgb * 2.0 * LIGHTMAP_OVERBRIGHT;
#else
	Out *= Texel1;
#endif
#endif

#ifdef SF_Texture2
	highp vec4 Texel2 = texture2D(uTexture2, vTexCoord2);
#ifndef SF_Fogmap
	Out *= Texel2;
#endif
#endif

#ifdef SF_Texture3
	highp vec4 Texel3 = texture2D(uTexture3, vTexCoord3) * 2.0;
#ifdef SF_Detail
	// TODO: XOpenGLDrv does some RGB->HSV->RGB magic on detail maps, we just * 2 instead
	highp float DetailScale = clamp(0.65 - vPosition.z / 380.0, 0.0, 1.0);
	Texel3 = mix(vec4(1.0), Texel3, DetailScale);
	Out.rgb *= Texel3.rgb;
#else
	Out.rgb *= Texel3.rgb;
#endif
#endif

	// Fog maps are a plain additive stage applied after the detail stage, with no
	// 2x scale and the previous alpha kept - matching the fixed-function reference
	// in NOpenGLDrv.cpp (GL_COMBINE_RGB=GL_ADD, GL_COMBINE_ALPHA=GL_REPLACE from
	// GL_PREVIOUS). Attenuating Out.rgb by the fog alpha instead erases the wall
	// texture as fog density rises.
#ifdef SF_Fogmap
	Out.rgb += Texel2.rgb;
#endif

#ifdef SF_VtxColor
	Out *= vVtxColor;
#endif

#ifdef SF_VtxFog
	Out.rgb = vVtxFog.rgb + Out.rgb * (1.0 - vVtxFog.a);
#endif

#ifndef SF_Modulated
	// True gamma ramp, same value desktop feeds SDL_SetWindowBrightness() (a pow
	// ramp, not a linear scale) - a linear multiply can never lift near-black
	// pixels, leaving shadowed areas pitch black. Same fix as UE1.
	//
	// Skipped for PF_Modulated draws (decals, shadow blobs): those rely on
	// glBlendFunc(GL_DST_COLOR, GL_SRC_COLOR) - a plain 2x multiply against
	// whatever is already in the framebuffer (itself already gamma-corrected
	// from its own draw). Their "invisible" neutral-gray fill (0.5) only
	// cancels out (2*0.5*Dst == Dst) if it reaches the blend stage
	// unmodified; re-applying this curve to it independently breaks that
	// cancellation (pow(0.5, 1/Gamma) != 0.5 for Gamma != 1), which showed up
	// as a visible light-grey square around every decal.
	highp float Gamma = 0.5 + 1.5 * uBrightness;
	Out.rgb = pow( max( Out.rgb, 0.0 ), vec3( 1.0 / Gamma ) );
#endif

	gl_FragColor = Out;
}

)""
