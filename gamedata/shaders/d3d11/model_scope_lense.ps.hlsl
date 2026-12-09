#include "common.hlsli"
#include "scope_ui.hlsli"

uniform float4 m_hud_params;
#include "scope_lens.hlsli"

// Reticle brightness picked with scope_brightness_plus/minus. The weapon passes the configured
// value divided by 3 in z (1/3 when not configured) and a non-zero w; both are zero without a weapon.
uniform float4 m_zoom_deviation;

float ReticleBrightness()
{
	return m_zoom_deviation.w > 0.0f ? saturate(m_zoom_deviation.z * 3.0f) : 1.0f;
}

struct v2p
{
    float2 tc0: TEXCOORD0;
    float3 tc1: TEXCOORD1;
    float4 c0: COLOR0;
};

// Smooth circular eyebox shadow without per-triangle ddx_fine/ddy_fine normals (curved multi-ring
// lenses such as SR-25/M24 Mark 4 showed radial triangle wedges and excessive edge shrinkage).
// In PiP mode the shadow shifts only with off-axis lens centre motion (sway, recoil, ADS entry),
// keeping the full glass opening up to the metal ocular rim when the eye is centred.
float parralax_fade(in float2 tc, in float3 Point)
{
	float2 Delta = tc - 0.5f;

	[branch]
	if (scope_pip_params.x > 0.0f && scope_pip_center.z > 0.5f)
	{
		uint Width, Height;
		s_scope_ui.GetDimensions(Width, Height);
		float2 Res = max(float2(Width, Height), 1.0f);
		float2 CenterOffset = (scope_pip_center.xy / Res - 0.5f) * 2.0f;
		CenterOffset.x *= Res.x / Res.y;
		float2 Shifted = Delta + CenterOffset * 0.35f;
		return smoothstep(0.50f, 0.455f, length(Shifted));
	}

	float2 ViewShift = float2(Point.x, -Point.y) / max(Point.z, 1e-4f) * 0.25f;
	return smoothstep(0.50f, 0.44f, length(Delta + ViewShift));
}

float4 main(v2p I, float4 pos2d : SV_POSITION) : SV_Target
{
	if (ScopeLensOcclusionPass())
	{
		return 1.0f;
	}

    if (m_hud_params.y * m_hud_params.a < 0.0001f)
	{
		return 0.0f;
	}

	// Differentiate the interpolated position, avoiding quantization in the HUD depth range.
	float Fade = parralax_fade(I.tc0, I.tc1);

    float4 t_base = s_base.Sample(smp_base, I.tc0);
	t_base.xyz = detonemap(t_base.xyz * ReticleBrightness());
	
    float4 t_vp2 = SampleScopeScene(I.tc0, pos2d.xy);
	
	t_vp2.xyz = ApplyScopeUIUV(t_vp2.xyz, ScopeUIUV(I.tc0, pos2d.xy));

	float alpha = m_hud_params.y * m_hud_params.a;
	float Vis = saturate(alpha * 2.0f - 1.0f) * Fade;
	t_vp2 *= Vis;

	// Subtle multi-coated AR glass sheen near the ocular rim, scaled by scene light (lens-scene-light)
	// so dark nights stay completely haze-free.
	float LensSceneLum = dot(L_ambient.xyz + L_hemi_color.xyz + L_sun_color.xyz, float3(0.2126f, 0.7152f, 0.0722f));
	float LensDay = smoothstep(1.0f, 1.6f, LensSceneLum);
	float2 GlassDelta = I.tc0 - 0.5f;
	float GlassR = length(GlassDelta);
	float RimSheen = smoothstep(0.24f, 0.47f, GlassR);
	float2 GlassDir = GlassDelta / max(GlassR, 1e-5f);
	float Glint = saturate(0.55f + 0.45f * dot(GlassDir, float2(-0.6f, -0.8f)));
	t_vp2.xyz += float3(0.18f, 0.52f, 0.44f) * (RimSheen * RimSheen * Glint * 0.035f * LensDay * Vis);
	
    float3 final = lerp(t_vp2.xyz, t_base.xyz, t_base.a);
    return float4(final.xyz, saturate(alpha * 2.0f) * ScopeLensVisibility(pos2d.xy));
}

