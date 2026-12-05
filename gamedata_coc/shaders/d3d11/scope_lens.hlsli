#ifndef SCOPE_LENS_HLSLI
#define SCOPE_LENS_HLSLI

// x: second-viewport pixels per pixel of the target the lens is drawn into; 0 without the scope picture-in-picture.
uniform float4 scope_pip_params;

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
		if (ScopeLensPixelOffset(LensUV, UVdX, UVdY, PixelOffset))
		{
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
		if (ScopeLensPixelOffset(LensUV, UVdX, UVdY, PixelOffset))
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

	[branch]
	if (m_hud_params.z > 0.0f)
	{
		// Gunslinger separates red and blue diagonally, increasingly towards the lens edge.
		float2 Offset = distance(LensUV, float2(0.5f, 0.5f)) * m_hud_params.zz;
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
