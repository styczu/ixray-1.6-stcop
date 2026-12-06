#include "StdAfx.h"
#include "ui_af_params.h"
#include "UIConditionFormat.h"
#include "../ProtectionValues.h"
#include "../../xrUI/Widgets/UIStatic.h"

#include "../Actor.h"
#include "../Artefact.h"
#include "../ActorCondition.h"
#include "../inventory_item.h"
#include "../CustomOutfit.h"
#include "../ArmorDurability.h"

#include "object_broker.h"
#include "../../xrUI/UIXmlInit.h"
#include "../../xrUI/UIHelper.h"
#include "../../xrEngine/string_table.h"

CUIArtefactParams::CUIArtefactParams(const CParamType& type)
{
	for ( u32 i = 0; i < ALife::eHitTypeWound_2; ++i )
	{
		m_immunity_item[i] = nullptr;
	}
	for ( u32 i = 0; i < ALife::eRestoreTypeMax; ++i )
	{
		m_restore_item[i] = nullptr;
	}

	m_disp_condition = nullptr;
	m_additional_weight = nullptr;
	m_af_slots = nullptr;
	m_jump_height_modifier = nullptr;
	m_movement_speed_modifier = nullptr;
	m_sleepiness_restore_speed = nullptr;
	m_equipment_durability_modifier = nullptr;
	m_inventory_weight_modifier = nullptr;
	m_weapon_durability_modifier = nullptr;
	m_intoxication_decay_modifier = nullptr;

	object_type = type;
	m_Prop_line = nullptr;
}

namespace
{
template<typename T>
void DeleteUiChild(T*& item)
{
	if (!item)
	{
		return;
	}

	if (CUIWindow* parent = item->GetParent())
	{
		parent->DetachChild(item);
	}

	xr_delete(item);
}
} // namespace

CUIArtefactParams::~CUIArtefactParams()
{
	DetachAll();

	delete_data(m_immunity_item);
	delete_data(m_restore_item);

	DeleteUiChild(m_disp_condition);
	DeleteUiChild(m_additional_weight);
	DeleteUiChild(m_af_slots);
	DeleteUiChild(m_jump_height_modifier);
	DeleteUiChild(m_movement_speed_modifier);
	DeleteUiChild(m_sleepiness_restore_speed);
	DeleteUiChild(m_equipment_durability_modifier);
	DeleteUiChild(m_inventory_weight_modifier);
	DeleteUiChild(m_weapon_durability_modifier);
	DeleteUiChild(m_intoxication_decay_modifier);
	DeleteUiChild(m_Prop_line);
}

constexpr std::tuple<ALife::EHitType, const char*, const char*, float, bool, const char*> af_immunity[] =
{
    //{ ALife::eHitType,			"section",                  "caption",                                  magnitude, sign_inverse, "unit" }
    { ALife::eHitTypeBurn,			"burn_immunity",            "ui_inv_outfit_burn_protection",            100.0f,      false,        "%" },
    { ALife::eHitTypeShock,			"shock_immunity",           "ui_inv_outfit_shock_protection",           100.0f,      false,        "%" },
    { ALife::eHitTypeChemicalBurn,	"chemical_burn_immunity",   "ui_inv_outfit_chemical_burn_protection",   100.0f,      false,        "%" },
    { ALife::eHitTypeRadiation,		"radiation_immunity",       "ui_inv_outfit_radiation_protection",       -100.0f,     true,        "%" },
    { ALife::eHitTypeTelepatic,		"telepatic_immunity",       "ui_inv_outfit_telepatic_protection",       100.0f,      false,        "%" },
    { ALife::eHitTypeWound,			"wound_immunity",           "ui_inv_outfit_wound_protection",           100.0f,      false,        "%" },
    { ALife::eHitTypeFireWound,		"fire_wound_immunity",      "ui_inv_outfit_fire_wound_protection",      100.0f,      false,        "%" },
    { ALife::eHitTypeStrike,		"strike_immunity",          "ui_inv_outfit_strike_protection",          100.0f,      false,        "%" },
    { ALife::eHitTypeExplosion,		"explosion_immunity",       "ui_inv_outfit_explosion_protection",       100.0f,      false,        "%" },
};

constexpr std::tuple<ALife::EConditionRestoreType, const char*, const char*, float, bool, const char*> af_restore[] =
{
	//{ ALife::EConditionRestoreType,   "section",                  "caption",          magnitude, sign_inverse, "unit" }
	{ ALife::eHealthRestoreSpeed,       "health_restore_speed",     "ui_inv_health",    100.0f,    false,        "%" },
	{ ALife::eSatietyRestoreSpeed,      "satiety_restore_speed",    "ui_inv_satiety",   100.0f,    false,        "%" },
	{ ALife::eThirstRestoreSpeed,       "thirst_restore_speed",     "ui_inv_thirst",     1.0f,     false,        nullptr },
	{ ALife::ePowerRestoreSpeed,        "power_restore_speed",      "ui_inv_power",     1.0f,      false,        nullptr },
	{ ALife::eBleedingRestoreSpeed,     "bleeding_restore_speed",   "ui_inv_bleeding",  100.0f,    false,        "%" },
	{ ALife::eRadiationRestoreSpeed,    "radiation_restore_speed",  "ui_inv_radiation", 1.0f,	    true,        nullptr },
};

const char* af_actor_param_names[] = 
{
	"satiety_health_v",
	"satiety_v",
	"thirst_power_v",
	"satiety_power_v",
	"wound_incarnation_v",
	"radiation_v",
};

static_assert(std::size(af_restore) == ALife::eRestoreTypeMax,
    "All restore types should be listed in the tuple above.");

// Artefakt nie podnosi progu jak kombinezon, tylko procentowo zmniejsza sile
// zrodla, ktora do progu dociera - dlatego piec wierszy stref ma wlasne nazwy
// ("Redukcja termiczna" obok "Ochrony termicznej" kombinezonu). Bez tekstu
// w tablicy stringow zostaje nazwa z af_immunity.
static const char* AfReductionCaption(ALife::EHitType hit_type)
{
	switch (hit_type)
	{
	case ALife::eHitTypeRadiation:		return "ui_uip_af_radiation_reduction";
	case ALife::eHitTypeBurn:			return "ui_uip_af_burn_reduction";
	case ALife::eHitTypeChemicalBurn:	return "ui_uip_af_chemical_burn_reduction";
	case ALife::eHitTypeTelepatic:		return "ui_uip_af_telepatic_reduction";
	case ALife::eHitTypeShock:			return "ui_uip_af_shock_reduction";
	default:							return nullptr;
	}
}

const char* af_params = "af_params";
void CUIArtefactParams::InitFromXml( CUIXml& xml )
{
	XML_NODE* stored_root = xml.GetLocalRoot();
	XML_NODE* base_node   = xml.NavigateToNode( af_params, 0 );
	if ( !base_node )
	{
		return;
	}
	CUIXmlInit::InitWindow( xml, af_params, 0, this );
	xml.SetLocalRoot( base_node );
	
	if (xml.NavigateToNode("prop_line"))
	{
		m_Prop_line = UIHelper::CreateStatic(xml, "prop_line", this);
		m_Prop_line->SetAutoDelete(false);
	}

	const char* name;
	if (xml.NavigateToNode("condition"))
	{
		m_disp_condition = CreateItem(xml, "condition", "st_condition");
	}
   	for (auto [id, section, caption, magnitude, sign_inverse, unit] : af_immunity)
    {
        m_immunity_item[id] = CreateItem(xml, section, magnitude, sign_inverse, unit, caption);
        const char* reduction_id = AfReductionCaption(id);
        if (m_immunity_item[id] && reduction_id)
        {
            const shared_str reduction = g_pStringTable->translate(reduction_id);
            if (xr_strcmp(reduction.c_str(), reduction_id) != 0)
                m_immunity_item[id]->SetCaption(reduction.c_str());
        }
    }
    for (auto [id, section, caption, magnitude, sign_inverse, unit] : af_restore)
    {
        m_restore_item[id] = CreateItem(xml, section, magnitude, sign_inverse, unit, caption);
    }
	
	if (xml.NavigateToNode("af_slots"))
	{
		m_af_slots = CreateItem(xml, "af_slots", "st_prop_artefact");
	}
	m_additional_weight = CreateItem(xml, "additional_weight", "ui_inv_weight", "ui_inv_outfit_additional_weight");
	m_jump_height_modifier = CreateItem(xml, "jump_height_modifier", 100.0f, false, "%", "jump_height_modifier");
	m_movement_speed_modifier = CreateItem(xml, "movement_speed_modifier", 100.0f, false, "%", "movement_speed_modifier");
	m_sleepiness_restore_speed = CreateItem(xml, "sleepiness_restore_speed", 10000.0f, false, nullptr, "sleepiness_restore_speed");
	m_equipment_durability_modifier = CreateItem(xml, "equipment_durability_modifier", 100.0f, false, "%", "equipment_durability_modifier");
	m_inventory_weight_modifier = CreateItem(xml, "inventory_weight_modifier", 100.0f, false, "%", "inventory_weight_modifier");
	// Klucze artefaktow z artefact-weapon-durability i artefact-intoxication-decay; wiersz powstaje
	// tylko, gdy XML dymka ma wezel (bez niego dymek jak dotad).
	m_weapon_durability_modifier = CreateItem(xml, "weapon_durability_modifier", 100.0f, false, "%", "weapon_durability_modifier");
	m_intoxication_decay_modifier = CreateItem(xml, "intoxication_decay_modifier", 100.0f, false, "%", "intoxication_decay_modifier");

	xml.SetLocalRoot( stored_root );
}

UIArtefactParamItem* CUIArtefactParams::CreateItem(CUIXml& uiXml, const char* section,
    float magnitude, bool isSignInverse, const shared_str& unit,
    shared_str translationId, shared_str translationId2 /*= nullptr*/)
{
	UIArtefactParamItem* item = new UIArtefactParamItem();

	const UIArtefactParamItem::InitResult result = item->Init(uiXml, section);
	switch (result)
	{
	case UIArtefactParamItem::InitResult::Failed:
		xr_delete(item);
		return nullptr;

	case UIArtefactParamItem::InitResult::Plain:
		item->SetDefaultValuesPlain(magnitude, isSignInverse, unit);
		break;
	}

	// use either translationId or translationId2
	// but set translationId if both unavailable
	shared_str name = g_pStringTable->translate(translationId);
	shared_str name2 = translationId2 != nullptr ? g_pStringTable->translate(translationId2) : nullptr;

	if (name != translationId && name2 != translationId2)
		item->SetCaption(name2.c_str());
	else
		item->SetCaption(name.c_str());

	item->SetAutoDelete(false);
	return item;
}

UIArtefactParamItem* CUIArtefactParams::CreateItem(CUIXml& uiXml, const char* section,
	shared_str translationId, shared_str translationId2 /*= nullptr*/)
{
	return CreateItem(uiXml, section, 1.0f, false, nullptr, translationId, translationId2);
}

bool CUIArtefactParams::Check(const shared_str& af_section)
{
	return !!pSettings->line_exist(af_section, "af_actor_properties");
}

// Pancerz: parametry z przedmiotu, z zainstalowanymi ulepszeniami (sekcja ma tylko
// wartosci bazowe; CArmorBase/CCustomOutfit::install_upgrade_impl je dodaje).
static float ArmourRestoreSpeed(CArmorBase& Armour, int Id, float Fallback)
{
	switch (Id)
	{
	case ALife::eHealthRestoreSpeed: return Armour.m_fHealthRestoreSpeed;
	case ALife::eSatietyRestoreSpeed: return Armour.m_fSatietyRestoreSpeed;
	case ALife::eThirstRestoreSpeed: return Armour.m_fThirstRestoreSpeed;
	case ALife::ePowerRestoreSpeed: return Armour.m_fPowerRestoreSpeed;
	case ALife::eBleedingRestoreSpeed: return Armour.m_fBleedingRestoreSpeed;
	case ALife::eRadiationRestoreSpeed: return Armour.m_fRadiationRestoreSpeed;
	default: return Fallback;
	}
}

void CUIArtefactParams::SetInfo(CInventoryItem& pInvItem)
{
	DetachAll();
	const bool HasSeparator = m_Prop_line && is_artefact();
	if (HasSeparator)
	{
		AttachChild(m_Prop_line);
	}

	CActor* actor = Level().CurrentViewEntity()->cast_actor();
	if (!actor)
	{
		return;
	}

	float val = 0.0f, max_val = 1.0f, h = 0.0f;
	Fvector2 pos {0,0};
	if (HasSeparator)
	{
		h = m_Prop_line->GetWndPos().y + m_Prop_line->GetWndSize().y;
	}

	const auto place = [&](UIArtefactParamItem* item)
    {
        Fvector2 pos = item->GetWndPos();
        pos.y = h;
        item->SetWndPos(pos);

        h += item->GetWndSize().y;
        AttachChild(item);
    };

	const auto setValue = [&](UIArtefactParamItem* item, float value)
    {
        item->SetValue(value);
        place(item);
    };

	if (m_disp_condition && is_artefact() && static_cast<CArtefact*>(&pInvItem)->DegradationRate())
	{
		setValue(m_disp_condition, pInvItem.GetCondition());
	}

	const shared_str& af_section = pInvItem.m_section_id.c_str();

	if (is_artefact())
	{
		for (auto [id, immunity_section, immunity_caption, magnitude, sign_inverse, unit] : af_immunity)
		{
			if (!m_immunity_item[id])
				continue;

			shared_str const& hit_absorbation_sect = pSettings->r_string(af_section, "hit_absorbation_sect");
			val = pSettings->r_float(hit_absorbation_sect, immunity_section);
			if ((!m_immunity_item[id]->GetLegacyMode() && fis_zero(val)) 
				|| (m_immunity_item[id]->GetLegacyMode() && fsimilar(val, 1.0f)))
			{
				continue;
			}
			if (!m_immunity_item[id]->GetLegacyMode() && Protection::IsZoneType(id))
			{
				// Redukcja tej sztuki w jej stanie z tej samej formuly co trafienie
				// (krzywa ze skala albo model mnoznikowy pasa).
				m_immunity_item[id]->SetReduction(1.0f - actor->ArtefactHitMultiplier(id, pInvItem.cast_artefact()));
				place(m_immunity_item[id]);
				continue;
			}
			if (!m_immunity_item[id]->GetLegacyMode())
			{
				max_val = actor->conditions().GetZoneMaxPower(id);
				val /= max_val;
			}
			else
			{
				val = (1.0f - val);
			}
			setValue(m_immunity_item[id], val * pInvItem.GetCondition());
		}

		for (auto [id, restore_section, restore_caption, magnitude, sign_inverse, unit] : af_restore)
		{
			if (!m_restore_item[id])
				continue;

			float actor_val = READ_IF_EXISTS(pSettings, r_float, "actor_condition", af_actor_param_names[id], 1.0f);
			val = READ_IF_EXISTS(pSettings, r_float, af_section, restore_section, 0.0f);
			if (CArmorBase* Armour = pInvItem.cast_armorbase())
				val = ArmourRestoreSpeed(*Armour, id, val);
			const bool unitRow = !m_restore_item[id]->GetLegacyMode();
			const bool regenerationRow = unitRow && (id == ALife::eHealthRestoreSpeed || id == ALife::ePowerRestoreSpeed)
				&& ConditionUi::RegenerationUnitsEnabled();
			const bool radiationRow = unitRow && id == ALife::eRadiationRestoreSpeed && ConditionUi::RadiationUnitsEnabled();
			// Tempo regeneracji jest male, wiec wiersz znika tylko przy dokladnym zerze.
			if (regenerationRow ? val == 0.0f : fis_zero(val))
			{
				continue;
			}
			if (regenerationRow)
			{
				m_restore_item[id]->SetCaption(g_pStringTable->translate(id == ALife::eHealthRestoreSpeed
					? "ui_uip_item_reg_health" : "ui_uip_item_reg_power").c_str());
				m_restore_item[id]->SetRegenerationRate(val * pInvItem.GetCondition());
				place(m_restore_item[id]);
				continue;
			}
			if (radiationRow)
			{
				const char* key = val > 0.0f ? "ui_uip_item_rad_emission" : "ui_uip_item_rad_absorption";
				m_restore_item[id]->SetCaption(g_pStringTable->translate(key).c_str());
				m_restore_item[id]->SetRadiationRate(val * pInvItem.GetCondition());
				place(m_restore_item[id]);
				continue;
			}
			if (m_restore_item[id]->GetLegacyMode())
			{
				val /= actor_val;
			}
			setValue(m_restore_item[id], val * pInvItem.GetCondition());
		}

		if (m_jump_height_modifier)
		{
			val = READ_IF_EXISTS(pSettings, r_float, af_section, "jump_height_modifier", 0.0f);
			if (!fis_zero(val))
			{
				// Modyfikator mnozy predkosc wybicia (Actor_Movement.cpp), a wysokosc skoku rosnie
				// z jej kwadratem: wiersz pokazuje zmiane wysokosci jednej sztuki w jej stanie.
				const float speed = std::max(0.0f, 1.0f + val * pInvItem.GetCondition());
				setValue(m_jump_height_modifier, speed * speed - 1.0f);
			}
		}

		if (m_movement_speed_modifier)
		{
			val = READ_IF_EXISTS(pSettings, r_float, af_section, "movement_speed_modifier", 0.0f);
			if (!fis_zero(val))
			{
				setValue(m_movement_speed_modifier, val * pInvItem.GetCondition());
			}
		}

		if (m_sleepiness_restore_speed)
		{
			val = READ_IF_EXISTS(pSettings, r_float, af_section, "sleepiness_restore_speed", 0.0f);
			if (!fis_zero(val))
			{
				setValue(m_sleepiness_restore_speed, val * pInvItem.GetCondition());
			}
		}

		if (m_equipment_durability_modifier)
		{
			val = READ_IF_EXISTS(pSettings, r_float, af_section, "equipment_durability_modifier", 1.0f);
			if (!fsimilar(val, 1.0f))
			{
				if (m_equipment_durability_modifier->GetLegacyMode())
					setValue(m_equipment_durability_modifier, (1.0f - val) * pInvItem.GetCondition());
				else
				{
					// Trwalosc pancerza w punktach skali dymka pancerza (ui-armor-belt-durability):
					// jedna sztuka na pasie mnozy zuzycie kombinezonu i helmu przez 1 + (m - 1) x stan.
					const float factor = std::max(1.0f + (val - 1.0f) * pInvItem.GetCondition(), 0.001f);
					m_equipment_durability_modifier->SetCaption(g_pStringTable->translate("ui_uip_armor_belt_durability").c_str());
					m_equipment_durability_modifier->SetDurabilityPoints(ArmorDurability::FactorPoints(factor));
					place(m_equipment_durability_modifier);
				}
			}
		}

		if (m_inventory_weight_modifier)
		{
			val = READ_IF_EXISTS(pSettings, r_float, af_section, "inventory_weight_modifier", 1.0f);
			if (!fsimilar(val, 1.0f))
			{
				setValue(m_inventory_weight_modifier, (1.0f - val) * pInvItem.GetCondition());
			}
		}

		// Wolniejsze zuzycie broni: dodatnie = mniej zuzycia (1 - mnoznik) x stan.
		if (m_weapon_durability_modifier)
		{
			val = READ_IF_EXISTS(pSettings, r_float, af_section, "weapon_durability_modifier", 1.0f);
			if (!fsimilar(val, 1.0f))
			{
				setValue(m_weapon_durability_modifier, (1.0f - val) * pInvItem.GetCondition());
			}
		}

		// Szybszy spadek zatrucia lekami: udzial x stan.
		if (m_intoxication_decay_modifier)
		{
			val = READ_IF_EXISTS(pSettings, r_float, af_section, "intoxication_decay_modifier", 0.0f);
			if (!fis_zero(val))
			{
				setValue(m_intoxication_decay_modifier, val * pInvItem.GetCondition());
			}
		}
	}
	else if (!is_backpack())
	{
		u32 count = READ_IF_EXISTS(pSettings, r_u32, af_section, "artefact_count", 0);
		if (CCustomOutfit* Outfit = pInvItem.cast_outfit())
			count = Outfit->get_artefact_count();
		if (count > 0 && m_af_slots)
		{
			setValue(m_af_slots, count);
		}
	}

	if (m_additional_weight)
	{
		val	= READ_IF_EXISTS(pSettings, r_float, af_section, "additional_inventory_weight", 0.0f);
		if (CCustomOutfit* Outfit = pInvItem.cast_outfit())
			val = Outfit->m_additional_weight;
		if ( !fis_zero(val) )
		{
			setValue(m_additional_weight, val * (is_artefact() ? pInvItem.GetCondition() : 1));
		}
	}

	SetHeight( h );
}
