#ifndef SCOPE_LENS_HLSLI
#define SCOPE_LENS_HLSLI

// x: second-viewport pixels per pixel of the target the lens is drawn into; 0 without the scope picture-in-picture.
// y: 1 while the renderer marks where the HUD in front hides the lenses (ScopeLensOcclusionPass).
// zw: shift from a display pixel to s_scope_lens_occlusion, in texture coordinates (TAA jitter of that target).
uniform float4 scope_pip_params;
// xy: projected display pixel position of the lens centre (UV 0.5, 0.5); z: 1 when valid, 0 to fall back to UV Jacobian.
uniform float4 scope_pip_center;
// Render resolution; 1 where the HUD drawn before the lenses hides them. Valid with scope_pip_params.x > 0.
Texture2D s_scope_lens_occlusion;

// The lens is drawn after upscaling without a depth buffer: the renderer first draws it at render resolution with
// the depth test inverted, and the lens shaders then output 1 (geometry coverage only).
bool ScopeLensOcclusionPass()
{
	return scope_pip_params.y > 0.5f;
}

// Share of this display pixel where the lens is not hidden by the HUD in front of it (scope housing, weapon).
// Filtered, so the edge of the housing stays smooth at display resolution.
float ScopeLensVisibility(float2 ScreenPosition)
{
	[branch]
	if (scope_pip_params.x > 0.0f && scope_pip_params.y < 0.5f)
	{
		// s_scope_ui has display resolution, the target of the lenses with the picture-in-picture.
		uint Width, Height;
		s_scope_ui.GetDimensions(Width, Height);
		float2 UV = ScreenPosition / float2(Width, Height) + scope_pip_params.zw;
		return 1.0f - s_scope_lens_occlusion.SampleLevel(smp_rtlinear, UV, 0).r;
	}

	return 1.0f;
}

// Where the lens samples the scene. Without the scope picture-in-picture: the screen pixel behind the lens.
// With it the renderer draws the lens after upscaling, at display resolution, and the scene comes from the second
// viewport, centred on the lens centre (texture coordinates 0.5, 0.5). The second viewport has the FOV the whole
// screen used to get, magnified further so that one of its pixels covers about one display pixel
// (scope_pip_params.x). The lens UV Jacobian gives the mapping, so the orientation and size of each lens model need
// no setup.
bool ScopeLensPixelOffset(float2 LensUV, float2 UVdX, float2 UVdY, out float2 PixelOffset)
{
	PixelOffset = 0.0f;
	float Det = UVdX.x * UVdY.y - UVdY.x * UVdX.y;
	if (abs(Det) <= 1e-12f)
	{
		return false;
	}

	// Offset of this pixel from the lens centre, in pixels of the target.
	float2 UVOffset = LensUV - 0.5f;
	PixelOffset = float2(UVdY.y * UVOffset.x - UVdY.x * UVOffset.y, UVdX.x * UVOffset.y - UVdX.y * UVOffset.x) / Det;
	return true;
}

float2 ScopeScenePosition(float2 LensUV, float2 ScreenPosition)
{
	// Taken before any branch.
	float2 UVdX = ddx_fine(LensUV);
	float2 UVdY = ddy_fine(LensUV);

	[branch]
	if (scope_pip_params.x > 0.0f)
	{
		float2 PixelOffset;
		bool HasOffset = false;
		[branch]
		if (scope_pip_center.z > 0.5f)
		{
			PixelOffset = ScreenPosition - scope_pip_center.xy;
			HasOffset = true;
		}
		else
		{
			HasOffset = ScopeLensPixelOffset(LensUV, UVdX, UVdY, PixelOffset);
		}

		if (HasOffset)
		{
			// Subtle optical curvature near the rim (0 at center -> zero aim shift).
			float2 LensDelta = LensUV - 0.5f;
			float LensR2 = dot(LensDelta, LensDelta);
			PixelOffset *= (1.0f - 0.11f * LensR2);

			uint Width, Height;
			s_image.GetDimensions(Width, Height);
			return float2(Width, Height) * 0.5f + PixelOffset * scope_pip_params.x;
		}
	}

	return ScreenPosition;
}

// Texture coordinates of the scope UI (reticle) target, which has display resolution and the reticle at its
// centre. With the picture-in-picture the reticle follows the lens centre, one UI pixel per display pixel.
float2 ScopeUIUV(float2 LensUV, float2 ScreenPosition)
{
	float2 UVdX = ddx_fine(LensUV);
	float2 UVdY = ddy_fine(LensUV);

	[branch]
	if (scope_pip_params.x > 0.0f)
	{
		float2 PixelOffset;
		bool HasOffset = false;
		[branch]
		if (scope_pip_center.z > 0.5f)
		{
			PixelOffset = ScreenPosition - scope_pip_center.xy;
			HasOffset = true;
		}
		else
		{
			HasOffset = ScopeLensPixelOffset(LensUV, UVdX, UVdY, PixelOffset);
		}

		if (HasOffset)
		{
			uint Width, Height;
			s_scope_ui.GetDimensions(Width, Height);
			return 0.5f + PixelOffset / float2(Width, Height);
		}
	}

	return ScreenPosition * scaled_screen_res.zw;
}

float4 SampleScopeScene(float2 LensUV, float2 ScreenPosition)
{
	float2 ScenePosition = ScopeScenePosition(LensUV, ScreenPosition);

	float4 Color;
	[branch]
	if (scope_pip_params.x > 0.0f)
	{
		uint Width, Height;
		s_image.GetDimensions(Width, Height);
		float2 TexelSize = rcp(float2(Width, Height));
		float2 HalfTexel = TexelSize * 0.5f;
		Color = s_image.SampleLevel(smp_rtlinear, clamp(ScenePosition * TexelSize, HalfTexel, 1.0f - HalfTexel), 0);
	}
	else
	{
		Color = s_image[ScenePosition];
	}

	// Radial optical chromatic aberration near the rim (0 inside r <= 0.20 so centre & reticle stay sharp).
	float2 LensDelta = LensUV - 0.5f;
	float LensR = length(LensDelta);
	float Aberration = m_hud_params.z;
	if (scope_pip_params.x > 0.0f && Aberration <= 0.0f)
	{
		Aberration = 0.0011f;
	}

	[branch]
	if (Aberration > 0.0f && LensR > 0.20f)
	{
		float EdgeWeight = smoothstep(0.20f, 0.48f, LensR);
		float2 RadialDir = LensDelta / max(LensR, 1e-5f);
		float2 Offset = RadialDir * (EdgeWeight * EdgeWeight * Aberration);
		uint Width, Height;
		s_image.GetDimensions(Width, Height);
		float2 TexelSize = rcp(float2(Width, Height));
		float2 SceneUV = ScenePosition * TexelSize;
		float2 HalfTexel = TexelSize * 0.5f;
		Color.r = s_image.SampleLevel(smp_rtlinear, clamp(SceneUV + Offset, HalfTexel, 1.0f - HalfTexel), 0).r;
		Color.b = s_image.SampleLevel(smp_rtlinear, clamp(SceneUV - Offset, HalfTexel, 1.0f - HalfTexel), 0).b;
	}
	return Color;
}

#endif
