#ifndef SCOPE_LENS_HLSLI
#define SCOPE_LENS_HLSLI

// Where the lens samples the scene. Without the scope picture-in-picture: the screen pixel behind the lens.
// With it (m_hud_params.x, the renderer drew the second viewport this frame): the second viewport, centred on
// the lens centre (texture coordinates 0.5, 0.5) at one image pixel per screen pixel. The second viewport has the
// FOV the whole screen used to get, so the lens keeps the scope's magnification while the screen keeps g_fov.
// The lens UV Jacobian gives the mapping, so the orientation and size of each lens model need no setup.
float2 ScopeScenePosition(float2 LensUV, float2 ScreenPosition)
{
	// Taken before any branch.
	float2 UVdX = ddx_fine(LensUV);
	float2 UVdY = ddy_fine(LensUV);

	[branch]
	if (m_hud_params.x > 0.5f)
	{
		float Det = UVdX.x * UVdY.y - UVdY.x * UVdX.y;
		if (abs(Det) > 1e-12f)
		{
			// Screen offset of this pixel from the lens centre.
			float2 UVOffset = LensUV - 0.5f;
			float2 PixelOffset = float2(UVdY.y * UVOffset.x - UVdY.x * UVOffset.y, UVdX.x * UVOffset.y - UVdX.y * UVOffset.x) / Det;

			uint Width, Height;
			s_image.GetDimensions(Width, Height);
			return float2(Width, Height) * 0.5f + PixelOffset;
		}
	}

	return ScreenPosition;
}

float4 SampleScopeScene(float2 LensUV, float2 ScreenPosition)
{
	float2 ScenePosition = ScopeScenePosition(LensUV, ScreenPosition);

	float4 Color;
	[branch]
	if (m_hud_params.x > 0.5f)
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
