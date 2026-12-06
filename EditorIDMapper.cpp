#include "EditorIDMapper.h"

#include "obse/GameAPI.h"
#include "obse/Utilities.h"
#include "obse_common/SafeWrite.h"

#include <algorithm>
#include <cctype>

// ============================================================
//  Global map instance
// ============================================================

EditorIDMap g_editorIDMap;

static const char g_emptyString[] = "";

// ============================================================
//  Game internal EditorID table
// ============================================================

const void* g_EditorIDTable = (const void*)0x00B06164;
const UInt32 kNiTStringPointerMap_Add = 0x00412D30;

// ============================================================
//  EditorIDMap implementation
// ============================================================

static UInt32 g_orcWeatherTarget = 0;

std::string EditorIDMap::ToLower(const char* s)
{
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(),
        [](unsigned char c) { return std::tolower(c); });
    return out;
}

void EditorIDMap::Capture(const char* editorID, TESForm* form)
{
    if (!editorID || !editorID[0] || !form) return;

    auto& formList = m_editorIDMap[ToLower(editorID)];
    if (std::find(formList.begin(), formList.end(), form) == formList.end())
    {
        formList.push_back(form);
        
        // Also add to the game's internal EditorID table so console commands like PlaceAtMe can resolve EditorIDs
        UInt32 length = strlen(editorID);
        char* allocString = (char*)FormHeap_Allocate(length + 1);
        strcpy_s(allocString, length + 1, editorID);
        ThisStdCall(kNiTStringPointerMap_Add, (void*)g_EditorIDTable, allocString, form);
    }

    m_formIDMap[form->refID] = editorID;
}

UInt32 EditorIDMap::Lookup(const char* editorID) const
{
    if (!editorID || !editorID[0]) return 0;

    std::string lower = ToLower(editorID);

    auto it = m_editorIDMap.find(lower);
    if (it == m_editorIDMap.end() || it->second.empty())
        return 0;

    // Return the form with the highest mod index (last-loaded mod wins)
    TESForm* best = nullptr;
    UInt8    bestModIndex = 0;

    for (TESForm* form : it->second)
    {
        if (!form) continue;
        UInt8 modIndex = static_cast<UInt8>(form->refID >> 24);
        if (!best || modIndex > bestModIndex)
        {
            best = form;
            bestModIndex = modIndex;
        }
    }

    return best ? best->refID : 0;
}

const char* EditorIDMap::ReverseLookup(UInt32 formID) const
{
    auto it = m_formIDMap.find(formID);
    if (it == m_formIDMap.end()) return nullptr;
    return it->second.c_str();
}

// ============================================================
//  VTBL hook
// ============================================================

struct VTBLEntry
{
    UInt32      address;
    const char* className;
};

static const UInt32 kGetEditorID_VTBLOffset = 0xD4;
static const UInt32 kSetEditorID_VTBLOffset = 0xD8;

static const VTBLEntry kVTBLTable[] =
{
    { 0x00A52C6C, "TESClass"        },
    { 0x00A53524, "TESFaction"      },
    { 0x00A53654, "TESHair"         },
    { 0x00A53414, "TESEyes"         },
    { 0x00A548FC, "TESRace"         },
    { 0x00A54EFC, "TESSkill"        },
    { 0x00A32B14, "EffectSetting"   },
    { 0x00A49DA4, "Script"          },
    { 0x00A4656C, "TESLandTexture"  },
    { 0x00A33C84, "EnchantmentItem" },
    { 0x00A34C3C, "SpellItem"       },
    { 0x00A52524, "BirthSign"       },
    { 0x00A43CB4, "TESObjectACTI"   },
    { 0x00A43FB4, "TESObjectAPPA"   },
    { 0x00A441BC, "TESObjectARMO"   },
    { 0x00A44454, "TESObjectBOOK"   },
    { 0x00A44644, "TESObjectCLOT"   },
    { 0x00A44824, "TESObjectCONT"   },
    { 0x00A44A54, "TESObjectDOOR"   },
    { 0x00A33F5C, "IngredientItem"  },
    { 0x00A4319C, "TESObjectLIGH"   },
    { 0x00A44CA4, "TESObjectMISC"   },
    { 0x00A44DEC, "TESObjectSTAT"   },
    { 0x00A4280C, "TESGrass"        },
    { 0x00A44FB4, "TESObjectTREE"   },
    { 0x00A41B1C, "TESFlora"        },
    { 0x00A41D1C, "TESFurniture"    },
    { 0x00A45354, "TESObjectWEAP"   },
    { 0x00A4068C, "TESAmmo"         },
    { 0x00A53DD4, "TESNPC"          },
    { 0x00A5324C, "TESCreature"     },
    { 0x00A42B9C, "TESLevCreature"  },
    { 0x00A456F4, "TESSoulGem"      },
    { 0x00A42A4C, "TESKey"          },
    { 0x00A3217C, "AlchemyItem"     },
    { 0x00A4592C, "TESSubSpace"     },
    { 0x00A45534, "TESSigilStone"   },
    { 0x00A42DC4, "TESLevItem"      },
    { 0x00A47FEC, "TESWeather"      },
    { 0x00A45C9C, "TESClimate"      },
    { 0x00A3FEE4, "TESRegion"       },
    { 0x00A46C44, "TESObjectREFR"   },
    { 0x00A53774, "TESIdleForm"     },
    { 0x00A6743C, "TESPackage"      },
    { 0x00A407F4, "TESCombatStyle"  },
    { 0x00A4997C, "TESLoadScreen"   },
    { 0x00A42F1C, "TESLevSpell"     },
    { 0x00A43DFC, "TESObjectANIO"   },
    { 0x00A47F0C, "TESWaterForm"    },
    { 0x00A419EC, "TESEffectShader" },
    { 0x00A6FC9C, "Character"       },
    { 0x00A6E074, "Actor"           },
    { 0x00A710F4, "Creature"        },
};

static const UInt32 kVTBLTableSize = sizeof(kVTBLTable) / sizeof(kVTBLTable[0]);

static bool __fastcall Hook_SetEditorID(TESForm* form, void* edx, const char* editorID)
{
    g_editorIDMap.Capture(editorID, form);

    return true;
}

static bool __fastcall Hook_SetEditorIDCELL(TESForm* form, void* edx, const char* editorID)
{
    g_editorIDMap.Capture(editorID, form);
    ThisStdCall(0x004C9FC0, form, editorID);

    return true;
}

static bool __fastcall Hook_SetEditorIDWRLD(TESForm* form, void* edx, const char* editorID)
{
    g_editorIDMap.Capture(editorID, form);
    ThisStdCall(0x004EF3C0, form, editorID);

    return true;
}

const char* __cdecl GetEditorIDFromMapper(TESForm* form)
{
    return g_editorIDMap.ReverseLookup(form->refID);
}

static const char* __fastcall Hook_GetEditorIDWRLD(TESForm* form, void* edx)
{
    const char* editorID = (const char*)ThisStdCall(0x4EF3B0, form);
    if (!editorID && form)
    {
        editorID = GetEditorIDFromMapper(form);
    }
    return editorID;
}

static const char* __fastcall Hook_GetEditorIDCELL(TESForm* form, void* edx)
{
    const char* editorID = (const char*)ThisStdCall(0x4CCBC0, form);
    if (!editorID && form)
    {
        editorID = GetEditorIDFromMapper(form);
    }
    return editorID;
}

__declspec(naked) void Hook_ReturnEmptyString()
{
    __asm {
        push ecx
        push ecx              // arg: TESForm* this
        call GetEditorIDFromMapper
        add  esp, 4
        pop  ecx
        test eax, eax
        jz   original
        retn
        original :
        mov  eax, offset g_emptyString
            retn
    }
}

static void __cdecl CaptureThunk(TESForm* form, const char* editorID)
{
    g_editorIDMap.Capture(editorID, form);
}

__declspec(naked) void Stub_WeatherEDID()
{
    __asm {
        pushad
        pushfd
        push ebx            // editorID buffer
        push edi            // this
        call CaptureThunk
        add  esp, 8
        popfd
        popad
        jmp  dword ptr[g_orcWeatherTarget]
    }
}

void EditorIDMap::InstallWeatherEDIDStub()
{
    UInt8* p = (UInt8*)0x004EE04E;
    if (p[0] == 0xE9)
    {
        g_orcWeatherTarget = (UInt32)(p + 5) + *(SInt32*)(p + 1);
        WriteRelJump(0x004EE04E, (UInt32)Stub_WeatherEDID);
        _MESSAGE("TESWeather EDID stub installed, chaining to %08X", g_orcWeatherTarget);
    }
    else
        _MESSAGE("TESWeather EDID call site not detoured; vtable hook should work");
}

void EditorIDMapper_Install()
{
    for (UInt32 i = 0; i < kVTBLTableSize; ++i)
    {
        UInt32 addrSet = kVTBLTable[i].address + kSetEditorID_VTBLOffset;
        SafeWrite32(addrSet, (UInt32)Hook_SetEditorID);
        _MESSAGE("EditorIDMapper: patched SetEditorID for %s at 0x%08X", kVTBLTable[i].className, addrSet);
    }
    UInt32 addrWRLDSet = 0xA48374;
    SafeWrite32(addrWRLDSet, (UInt32)Hook_SetEditorIDWRLD);
    _MESSAGE("EditorIDMapper: patched SetEditorID for TESWorldspace at 0x00A48374");

    UInt32 addrCELLSet = 0xA46AAC;
    SafeWrite32(addrCELLSet, (UInt32)Hook_SetEditorIDCELL);
    _MESSAGE("EditorIDMapper: patched SetEditorID for TESObjectCELL at 0x00A46AAC");

    UInt32 addrWRLDGet = 0xA48370;
    SafeWrite32(addrWRLDGet, (UInt32)Hook_GetEditorIDWRLD);
    _MESSAGE("EditorIDMapper: patched GetEditorID for TESWorldspace at 0x00A48370");

    UInt32 addrCELLGet = 0xA46AA8;
    SafeWrite32(addrCELLGet, (UInt32)Hook_GetEditorIDCELL);
    _MESSAGE("EditorIDMapper: patched GetEditorID for TESObjectCELL at 0x00A46AA8");

    WriteRelJump(0x004129A0, (UInt32)&Hook_ReturnEmptyString);

    _MESSAGE("EditorIDMapper: %u VTBLs patched", kVTBLTableSize);

}