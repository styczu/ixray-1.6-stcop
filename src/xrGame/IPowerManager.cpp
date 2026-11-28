#include "StdAfx.h"
#include "IPowerManager.h"
#include "Actor.h"
#include "Inventory.h"
#include "ai_object_location.h"
#include "alife_simulator_base.h"
#include "alife_simulator.h"
#include "UICellItem.h"
#include "../xrUI/UIXmlInit.h"
#include "CustomDetector.h"
#include "PDA.h"
#include "../xrEngine/xr_ioc_cmd.h"
#include "../xrEngine/XR_IOConsole.h"

// Addon options (ixr_options), not saved in user.ltx. 0 = the device section's power_drain_value.
// Minutes of use one full power cell lasts in an artefact detector (switched on in hand) and in
// the player's PDA (menu open); the cell's max_power counts as one full cell.
float g_PowerDetectorMinutes = 0.f;
float g_PowerPdaMinutes = 0.f;

namespace
{
	class CCC_DevicePowerFloat : public CCC_Float
	{
	public:
		CCC_DevicePowerFloat(const char* N, float* V, float Min, float Max) : CCC_Float(N, V, Min, Max) {}
		void Save(IWriter*) override {}
	};
}

void RegisterDevicePowerConsoleCommands()
{
	CMD4(CCC_DevicePowerFloat, "power_detector_minutes", &g_PowerDetectorMinutes, 0.f, 1440.f);
	CMD4(CCC_DevicePowerFloat, "power_pda_minutes", &g_PowerPdaMinutes, 0.f, 1440.f);
	extern float g_PowerCellCost;
	CMD4(CCC_DevicePowerFloat, "power_cell_cost", &g_PowerCellCost, 0.f, 100000.f);
}

IPowerManager::IPowerManager()
{
	Device.seqFrame.Add(this, REG_PRIORITY_LOW - 5000);
}

IPowerManager::~IPowerManager()
{
	Device.seqFrame.Remove(this);
}

void IPowerManager::Load(const char* section, CInventoryItem* iitem)
{
	if (!initialized)
	{
		return;
	}

	SetUsePowerCell(READ_IF_EXISTS(pSettings, r_bool, section, "use_power_cells", false));
	if (GetUsePowerCell()) 
	{
		m_allowed_power_cells_sections.clear();
		if (pSettings->line_exist(section, "allowed_power_cells_sections"))
		{
			m_allowed_power_cells_sections = xr_string(pSettings->r_string(section, "allowed_power_cells_sections")).RemoveWhitespaces().Split(',');
			if (!m_allowed_power_cells_sections.empty())
			{
				for (xr_string& section : m_allowed_power_cells_sections)
				{
					iitem->m_HiglightRelatedItemSections.push_back(section.c_str());
				}
			}
		}
	}

	SetUsePowerBank(READ_IF_EXISTS(pSettings, r_bool, section, "use_power_bank", false));
	SetPowerDrainValue(READ_IF_EXISTS(pSettings, r_float, section, "power_drain_value", 0.f));
}

PowerBank* IPowerManager::GetPowerBank()
{
	if (CActor* act = Actor())
	{
		if (PIItem item_from_slot = act->inventory().ItemFromSlot(POWER_BANK_SLOT))
		{
			return smart_cast<PowerBank*>(item_from_slot);
		}
	}

	return nullptr;
}

void IPowerManager::DrainPower()
{
	if (!initialized || !is_enabled || GetPowerDrainValue() <= 0.f || Device.Paused())
	{
		return;
	}

	// power_drain_value is energy per second of game frame time, not per frame. An option in
	// minutes replaces it for detectors and PDAs; a device without power keys never drains.
	float per_second = GetPowerDrainValue();
	const float minutes = smart_cast<CCustomDetector*>(selfObject) != nullptr ? g_PowerDetectorMinutes
		: smart_cast<CPda*>(selfObject) != nullptr ? g_PowerPdaMinutes : 0.f;
	if (minutes > 0.f)
	{
		const float full = IsPowerCellInstalled() && m_power_cell.max_power > 0.f ? m_power_cell.max_power : 1.f;
		per_second = full / (minutes * 60.f);
	}
	const float drain = per_second * Device.fTimeDelta;

	if (GetUsePowerBank())
	{
		PowerBank* pwr_bank = GetPowerBank();
		if (pwr_bank != nullptr)
		{
			float power = pwr_bank->GetPower();
			if (power > 0.f)
			{
				pwr_bank->DecreasePower(drain);
				return;
			}
		}
	}

	if (GetUsePowerCell() && IsPowerCellInstalled())
	{
		m_power_cell.current_power -= drain;
		clamp(m_power_cell.current_power, 0.f, m_power_cell.max_power);
	}
}

float IPowerManager::GetLeftPowerValue()
{
	if (!initialized)
	{
		return 0.f;
	}

	if (GetUsePowerBank())
	{
		PowerBank* pwr_bank = GetPowerBank();
		if (pwr_bank != nullptr)
		{
			float power = pwr_bank->GetPower();
			if (power > 0.f)
			{
				return power;
			}
		}
	}

	if (GetUsePowerCell() && IsPowerCellInstalled())
	{
		return m_power_cell.current_power;
	}

	return 0.f;
}

bool IPowerManager::IsPowerCellInWhiteList(shared_str power_cell_section)
{
	size_t count = m_allowed_power_cells_sections.size();
	for (size_t i = 0; i < count; ++i)
	{
		if (!m_allowed_power_cells_sections[i].empty() && m_allowed_power_cells_sections[i] == power_cell_section.c_str())
		{
			return true;
		}
	}

	return false;
}

bool IPowerManager::IstallPowerCell(PowerCell* oPowerCell)
{
	if (!initialized || !GetUsePowerCell())
	{
		return false;
	}

	if (!IsPowerCellInWhiteList(oPowerCell->GetPowerCellData().section))
	{
		return false;
	}

	if (!IsPowerCellInstalled())
	{
		m_power_cell = oPowerCell->GetPowerCellData();
		oPowerCell->DestroyObject();
		is_power_cell_installed = true;

		return true;
	}

	return false;
}

extern CSE_Abstract* CALifeSimulator__spawn_item2(
	CALifeSimulator* self_,
	const char* section,
	const Fvector& position,
	u32 level_vertex_id,
	GameGraph::_GRAPH_ID game_vertex_id,
	ALife::_OBJECT_ID id_parent
);


bool IPowerManager::UnistallPowerCell()
{
	if (!initialized || !GetUsePowerCell() || await_object_id != u32(-1))
	{
		return false;
	}

	if (IsPowerCellInstalled())
	{
		m_parent = GetSelfObject()->cast_game_object()->H_Parent();
		if (m_parent != nullptr)
		{
			CInventoryOwner* nvOwner = m_parent->cast_inventory_owner();
			CInventoryBox* nvBox = m_parent->cast_inventory_box();
			if (nvOwner == nullptr && nvBox == nullptr)
			{
				return false;
			}

			CALifeSimulator* sim = const_cast<CALifeSimulator*>(&ai().alife());
			if (CSE_Abstract* s_obj = CALifeSimulator__spawn_item2(
				sim,
				m_power_cell.section.c_str(),
				m_parent->Position(),
				m_parent->cast_game_object()->ai_location().level_vertex_id(),
				m_parent->cast_game_object()->ai_location().game_vertex_id(),
				m_parent->ID()
			))
			{
				await_object_id = s_obj->ID;

				return true;
			}
		}
	}

	return false;
}

void IPowerManager::OnFrame()
{
	if (!initialized)
	{
		return;
	}

	DrainPower();

	if (!GetUsePowerCell())
	{
		return;
	}

	if (await_object_id != u32(-1))
	{
		if (CObject* co = Level().Objects.net_Find(await_object_id))
		{
			if (CInventoryItem* io = co->cast_inventory_item())
			{
				const float cond = m_power_cell.max_power > 0.f ? (m_power_cell.current_power / m_power_cell.max_power) : 0.f;
				io->SetCondition(cond);
				if (PowerCell* pcell = smart_cast<PowerCell*>(io))
				{
					pcell->SetPowerCellData(m_power_cell);
					await_object_id = u32(-1);
					is_power_cell_installed = false;
					m_power_cell.current_power = 0;
					m_power_cell.max_power = 0;
				}
			}
		}

	}
}

bool IPowerManager::OnPropertiesBoxForUsing(CUIPropertiesBox* m_UIPropertiesBox)
{
	if (GetUsePowerCell() && IsPowerCellInstalled() && await_object_id == u32(-1))
	{
		m_UIPropertiesBox->AddItem(
			"detach_power_cell",
			nullptr,
			DETACH_POWER_CELL
		);

		return true;
	}

	return false;
}

bool IPowerManager::OnProcessPropertiesBoxClicked(CUIPropertiesBox* m_UIPropertiesBox)
{
	if (GetUsePowerCell() && IsPowerCellInstalled())
	{
		switch (m_UIPropertiesBox->GetClickedItem()->GetTAG())
		{
		case DETACH_POWER_CELL:
			UnistallPowerCell();
			return true;
		}
	}

	return false;
}

void IPowerManager::net_save(NET_Packet& output_packet)
{
	output_packet.w_u8(is_power_cell_installed ? 1 : 0);
	output_packet.w_u8(is_enabled ? 1 : 0);
	output_packet.w_stringZ(m_power_cell.section);
	output_packet.w_float(m_power_cell.current_power);
	output_packet.w_float(m_power_cell.max_power);
	output_packet.w_u32(await_object_id);
}

void IPowerManager::net_load(IReader& input_packet)
{
	is_power_cell_installed = input_packet.r_u8() == 1 ? true : false;
	is_enabled = input_packet.r_u8() == 1 ? true : false;
	input_packet.r_stringZ(m_power_cell.section);
	m_power_cell.current_power = input_packet.r_float();
	m_power_cell.max_power = input_packet.r_float();
	await_object_id = input_packet.r_u32();
}