#ifndef SCOPE_UI_HLSLI
#define SCOPE_UI_HLSLI

Texture2D s_scope_ui;
uniform float4 scaled_screen_res;

float3 ApplyScopeUIUV(float3 Color, float2 UV)
{
	float4 UI = s_scope_ui.SampleLevel(smp_rtlinear, UV, 0);
	UI.xyz /= max(UI.w, EPS_S);
	return lerp(Color, UI.xyz, saturate(UI.w));
}

float3 ApplyScopeUI(float3 Color, float2 ScreenPosition)
{
	// The item UI target has display resolution; the scope world can be scaled.
	return ApplyScopeUIUV(Color, ScreenPosition * scaled_screen_res.zw);
}

#endif
