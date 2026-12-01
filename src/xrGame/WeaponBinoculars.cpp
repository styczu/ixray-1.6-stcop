#include "StdAfx.h"
#include "WeaponBinoculars.h"

#include "../xrEngine/xr_level_controller.h"
#include "../xrEngine/xr_ioc_cmd.h"
#include "../xrEngine/XR_IOConsole.h"

#include "Level.h"
#include "../../xrUI/Widgets/UIFrameWindow.h"
#include "WeaponBinocularsVision.h"
#include "object_broker.h"
#include "Inventory.h"
#include "HUDManager.h"
#include "../../xrUI/ui_base.h"

void CWeaponBinoculars::Load(const char* section)
{
	inherited::Load(section);

	// Sounds
	m_bVision = !!pSettings->r_bool(section, "vision_present");

	if (m_bVision)
	{
		if (TBinocularsVision* Vision = GetOrCreateComponent<TBinocularsVision>())
		{
			Vision->Load(section);
		}
	}

	m_flags.set(FUsingCondition, READ_IF_EXISTS(pSettings, r_bool, section, "use_condition", false));
}

bool CWeaponBinoculars::Action(u16 cmd, u32 flags)
{
	switch (cmd)
	{
	case kWPN_FIRE:
		return inherited::Action(kWPN_ZOOM, flags);
	}

	return inherited::Action(cmd, flags);
}

void CWeaponBinoculars::LoadSounds(const char* section)
{
	inherited::LoadSounds(section);

	m_sounds.LoadSound(section, "snd_zoomin", "sndZoomIn", false, SOUND_TYPE_ITEM_USING);
	m_sounds.LoadSound(section, "snd_zoomout", "sndZoomOut", false, SOUND_TYPE_ITEM_USING);
}

void GetZoomData(const float scope_factor, float& delta, float& min_zoom_factor)
{
	float def_fov = float(g_fov);
	float min_zoom_k = 0.3f;
	float zoom_step_count = 3.0f;
	float delta_factor_total = def_fov - scope_factor;
	VERIFY(delta_factor_total > 0);
	min_zoom_factor = def_fov - delta_factor_total * min_zoom_k;
	delta = (delta_factor_total * (1 - min_zoom_k)) / zoom_step_count;
}

static float LastBinocZoomFactor = 0.0f;

// Addon option (binoc_zoom_level console command, ixr_options), not saved in user.ltx.
// Magnification when the binoculars are zoomed in after being drawn:
// -1 (default): original behavior, the last ZoomInc/ZoomDec level is kept across draws.
// 0: minimum magnification (widest FOV) ... 3: maximum magnification (GetZoomData has 3 steps).
// A level changed with ZoomInc/ZoomDec is kept only until the binoculars are put away.
int g_binocZoomLevel = -1;

// Addon option (binoc_range console command, ixr_options), not saved in user.ltx.
// 1: distance to the crosshair target is shown under the crosshair while zoomed in. 0 (default): off.
int g_binocRange = 0;

// Addon option (binoc_range_color console command, ixr_options), not saved in user.ltx.
// Colour of the distance text as 0xRRGGBB written in decimal (default 16777215 = white).
int g_binocRangeColor = 0xFFFFFF;

void RegisterBinocularsZoomConsoleCommands()
{
	class CCC_BinocOption : public CCC_Integer
	{
	public:
		CCC_BinocOption(const char* N, int* V, int Min, int Max) : CCC_Integer(N, V, Min, Max) {}
		void Save(IWriter*) override {}
	};
	CMD4(CCC_BinocOption, "binoc_zoom_level", &g_binocZoomLevel, -1, 3);
	CMD4(CCC_BinocOption, "binoc_range", &g_binocRange, 0, 1);
	CMD4(CCC_BinocOption, "binoc_range_color", &g_binocRangeColor, 0, 0xFFFFFF);
}

void CWeaponBinoculars::OnStateSwitch(u8 S)
{
	inherited::OnStateSwitch(S);

	if (S == eShowing && g_binocZoomLevel >= 0)
	{
		LastBinocZoomFactor = 0.0f;
	}
}

void CWeaponBinoculars::OnZoomIn()
{
	if (H_Parent() && !IsZoomed())
	{
		m_sounds.StopSound("sndZoomOut");
		bool b_hud_mode = (Level().CurrentEntity() == H_Parent());
		m_sounds.PlaySound("sndZoomIn", H_Parent()->Position(), H_Parent(), b_hud_mode);
	}

	inherited::OnZoomIn();

	float delta, min_zoom_factor;
	GetZoomData(m_zoom_params.m_fScopeZoomFactor, delta, min_zoom_factor);

	if (LastBinocZoomFactor)
	{
		m_fRTZoomFactor = LastBinocZoomFactor;
	}
	else if (g_binocZoomLevel >= 0)
	{
		// min_zoom_factor is the widest FOV, i.e. the minimum magnification.
		m_fRTZoomFactor = min_zoom_factor - delta * g_binocZoomLevel;
	}
	else
	{
		m_fRTZoomFactor = CurrentZoomFactor();
	}
	clamp(m_fRTZoomFactor, m_zoom_params.m_fScopeZoomFactor, min_zoom_factor);
	SetZoomFactor(m_fRTZoomFactor);
}

void CWeaponBinoculars::OnZoomOut()
{
	if (H_Parent() && IsZoomed() && !IsRotatingToZoom())
	{
		m_sounds.StopSound("sndZoomIn");
		bool b_hud_mode = (Level().CurrentEntity() == H_Parent());
		m_sounds.PlaySound("sndZoomOut", H_Parent()->Position(), H_Parent(), b_hud_mode);
	}

	inherited::OnZoomOut();
}

bool CWeaponBinoculars::net_Spawn(CSE_Abstract* DC)
{
	inherited::net_Spawn(DC);
	return					true;
}

void CWeaponBinoculars::net_Destroy()
{
	inherited::net_Destroy();
	DestroyComponent<TBinocularsVision>();
}

extern u32 hud_adj_mode;
void CWeaponBinoculars::UpdateCL()
{
	inherited::UpdateCL();

	if (AllowBore())
	{
		CActor* pActor = H_Parent() ? H_Parent()->cast_actor() : NULL;
		if (pActor && !pActor->AnyMove() && this == pActor->inventory().ActiveItem())
		{
			if (hud_adj_mode == 0 && GetState() == eIdle && (Device.dwTimeGlobal - m_dw_curr_substate_time > 20000))
			{
				SwitchState(eBore);
				ResetSubStateTime();
			}
		}
	}

	//manage visible entities here...
	if (m_bVision && H_Parent() && IsZoomed() && !IsRotatingToZoom())
	{
		if (TBinocularsVision* Vision = GetComponent<TBinocularsVision>())
		{
			Vision->Update();
		}
	}
}

bool CWeaponBinoculars::render_item_ui_query()
{
	bool b_is_active_item = m_pInventory && m_pInventory->ActiveItem() == this;
	return b_is_active_item && H_Parent() && IsZoomed() && !IsRotatingToZoom();
}

// Distance to whatever the crosshair points at, shown under the crosshair.
// CHUDTarget keeps range = far_plane * 0.99 when the ray hits nothing, so a
// miss is detected by the empty rq_result and shown as a dash.
// The font section name must exist in fonts.ltx (GetFont creates a font from any name, and a missing
// TTF crashes the renderer); "ui_font_letterica18" is the section the compass bar uses.
static void DrawBinocularsRange()
{
	const collide::rq_result& RQ = HUD().GetCurrentRayQuery();
	const bool hit = RQ.O != nullptr || RQ.element >= 0;

	string32 text;
	if (hit)
	{
		xr_sprintf(text, "%d m", iFloor(RQ.range + 0.5f));
	}
	else
	{
		xr_strcpy(text, "---");
	}

	CGameFont* font = UI().Font().GetFont("ui_font_letterica18");
	Fvector2 pos;
	pos.set(UI_BASE_WIDTH / 2.0f, UI_BASE_HEIGHT / 2.0f + 40.0f);
	UI().ClientToScreenScaled(pos);
	font->SetColor(0xFF000000 | u32(g_binocRangeColor));
	font->SetAligment(CGameFont::alCenter);
	font->Out(pos.x, pos.y, "%s", text);
	font->OnRender();
}

void CWeaponBinoculars::render_item_ui()
{
	if (g_binocRange)
	{
		DrawBinocularsRange();
	}

	if (m_bVision)
	{
		if (TBinocularsVision* Vision = GetComponent<TBinocularsVision>())
		{
			Vision->Draw();
		}
	}

	inherited::render_item_ui();
}

void CWeaponBinoculars::ZoomInc()
{
	float delta, min_zoom_factor;
	GetZoomData(m_zoom_params.m_fScopeZoomFactor, delta, min_zoom_factor);

	float f = GetZoomFactor() - delta;
	clamp(f, m_zoom_params.m_fScopeZoomFactor, min_zoom_factor);
	SetZoomFactor(f);
	LastBinocZoomFactor = f;
}

void CWeaponBinoculars::ZoomDec()
{
	float delta, min_zoom_factor;
	GetZoomData(m_zoom_params.m_fScopeZoomFactor, delta, min_zoom_factor);

	float f = GetZoomFactor() + delta;
	clamp(f, m_zoom_params.m_fScopeZoomFactor, min_zoom_factor);
	SetZoomFactor(f);
	LastBinocZoomFactor = f;
}

void CWeaponBinoculars::save(NET_Packet& output_packet)
{
	inherited::save(output_packet);
	save_data(m_fRTZoomFactor, output_packet);
}

void CWeaponBinoculars::load(IReader& input_packet)
{
	inherited::load(input_packet);
	load_data(m_fRTZoomFactor, input_packet);
}

bool CWeaponBinoculars::GetBriefInfo(II_BriefInfo& info)
{
	info.clear();
	info.name._set(m_nameShort);
	info.icon._set(cNameSect());
	return true;
}

void CWeaponBinoculars::net_Relcase(CObject* object)
{
	if (TBinocularsVision* Vision = GetComponent<TBinocularsVision>())
	{
		Vision->remove_links(object);
	}
}