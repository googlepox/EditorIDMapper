#include "EditorIDMapper.h"
#include "EditorIDMapperAPI.h"

#include "obse/PluginAPI.h"
#include "obse_common/SafeWrite.h"
#include "obse/GameObjects.h"

IDebugLog        gLog("EditorIDMapper.log");
PluginHandle     g_pluginHandle = kPluginHandle_Invalid;
OBSEMessagingInterface* g_msgIntfc = nullptr;
OBSEScriptInterface* g_scriptIntfc = nullptr;
OBSEStringVarInterface* g_strVarIntfc = nullptr;

static bool ParseHexFormID(const char* str, UInt32& out)
{
    if (str[0] == '0' && (str[1] == 'x' || str[1] == 'X'))
        str += 2;

    size_t len = strlen(str);
    if (len == 0 || len > 8)
        return false;

    UInt32 val = 0;
    for (; *str; ++str)
    {
        char c = *str;
        UInt32 d;
        if (c >= '0' && c <= '9')      d = c - '0';
        else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
        else return false;
        val = (val << 4) | d;
    }

    out = val;
    return val != 0;
}

static bool Cmd_GetRuntimeEditorID_Execute(COMMAND_ARGS)
{
    TESForm* BaseObject = NULL;

    if (!g_scriptIntfc->ExtractArgsEx(paramInfo, arg1, opcodeOffsetPtr, scriptObj, eventList, &BaseObject) ||
        (thisObj == NULL && BaseObject == NULL))
    {
        g_strVarIntfc->Assign(PASS_COMMAND_ARGS, "");
        return true;
    }

    UInt32 FormID = 0;
    if (thisObj)
        FormID = thisObj->refID;
    else if (BaseObject)
        FormID = BaseObject->refID;

    const char* EditorID = g_editorIDMap.ReverseLookup(FormID);
    if (EditorID == NULL)
    {
        TESForm* fallbackForm = BaseObject ? BaseObject : thisObj;
        if (fallbackForm)
        {
            if (fallbackForm->IsReference())
            {
                TESObjectREFR* refr = OBLIVION_CAST(fallbackForm, TESForm, TESObjectREFR);
                if (refr && refr->baseForm)
                    fallbackForm = refr->baseForm;
            }
            EditorID = fallbackForm->GetEditorID();
            if (EditorID == NULL)
            {
                EditorID = fallbackForm->GetEditorID2();
            }
        }
    }

    if (EditorID == NULL)
        g_strVarIntfc->Assign(PASS_COMMAND_ARGS, "");
    else
    {
        g_strVarIntfc->Assign(PASS_COMMAND_ARGS, EditorID);

        if (IsConsoleMode())
            Console_Print("EditorID: %s", EditorID);
    }

    return true;
}


static bool Cmd_GetRuntimeEditorIDFromString_Execute(COMMAND_ARGS)
{
    char input[512] = { 0 };

    if (!g_scriptIntfc->ExtractArgsEx(paramInfo, arg1, opcodeOffsetPtr, scriptObj, eventList, &input))
    {
        g_strVarIntfc->Assign(PASS_COMMAND_ARGS, "");
        return true;
    }

    TESForm* form = NULL;

    if (input[0] != '\0')
    {
        UInt32 formID = g_editorIDMap.Lookup(input);
        if (formID == 0)
            ParseHexFormID(input, formID);

        if (formID != 0)
            form = LookupFormByID(formID);
    }
    else if (thisObj)
    {
        form = thisObj;
    }

    if (form && form->IsReference())
    {
        TESObjectREFR* refr = OBLIVION_CAST(form, TESForm, TESObjectREFR);
        if (refr && refr->baseForm)
            form = refr->baseForm;
    }

    const char* EditorID = NULL;
    if (form)
    {
        EditorID = g_editorIDMap.ReverseLookup(form->refID);
        if (EditorID == NULL)
            EditorID = form->GetEditorID();
        if (EditorID == NULL)
            EditorID = form->GetEditorID2();
    }

    if (EditorID == NULL)
    {
        g_strVarIntfc->Assign(PASS_COMMAND_ARGS, "");

        if (IsConsoleMode())
            Console_Print("GetRuntimeEditorID: no editor ID found");
    }
    else
    {
        g_strVarIntfc->Assign(PASS_COMMAND_ARGS, EditorID);

        if (IsConsoleMode())
            Console_Print("EditorID: %s", EditorID);
    }

    return true;
}

static bool Cmd_GetRuntimeForm_Execute(COMMAND_ARGS)
{
    UInt32* refResult = (UInt32*)result;
    *refResult = 0;

    char editorID[512];
    if (!g_scriptIntfc->ExtractArgsEx(paramInfo, arg1, opcodeOffsetPtr, scriptObj, eventList, &editorID))
        return true;

    if (editorID[0] == '\0')
        return true;

    UInt32 formID = g_editorIDMap.Lookup(editorID);
    if (formID == 0)
        ParseHexFormID(editorID, formID);

    TESForm* form = formID ? LookupFormByID(formID) : NULL;
    if (form)
    {
        *refResult = form->refID;

        if (IsConsoleMode())
            Console_Print("Form: 0x%08X (%s)", form->refID, editorID);
    }

    return true;
}

static ParamInfo kParams_GetRuntimeEditorID[1] =
{
    {	"base object",	kParamType_InventoryObject,	1	},
};

static ParamInfo kParams_GetRuntimeEditorIDFromString[1] =
{
    { "formID",	kParamType_String,	1 },
};

static ParamInfo kParams_GetRuntimeForm[1] =
{
    {	"editorID",	kParamType_String,	1	},
};

CommandInfo kCommandInfo_GetRuntimeEditorID =
{
    "GetRuntimeEditorID",
    "",
    0,
    "Returns the editorID of form",
    0,
    1,
    kParams_GetRuntimeEditorID,

    Cmd_GetRuntimeEditorID_Execute
};

CommandInfo kCommandInfo_GetRuntimeEditorIDFromString =
{
    "GetRuntimeEditorIDFromString",
    "",
    0,
    "Returns the editorID of a form string (supports formIDs)",
    0,
    1,
    kParams_GetRuntimeEditorIDFromString,

    Cmd_GetRuntimeEditorIDFromString_Execute
};

CommandInfo kCommandInfo_GetRuntimeForm =
{
    "GetRuntimeForm",
    "",
    0,
    "Returns the form from an editorID",
    0,
    1,
    kParams_GetRuntimeForm,

    Cmd_GetRuntimeForm_Execute
};


void MessageHandler(OBSEMessagingInterface::Message* msg)
{

    EditorIDMapper::MessageHandler(msg);
    if (!msg)
        return;

    if (msg->type == EditorIDMapper::kMessage_Query &&
        msg->dataLen == sizeof(EditorIDMapper::QueryData))
    {
        auto* data = static_cast<EditorIDMapper::QueryData*>(msg->data);
        data->formID = g_editorIDMap.Lookup(data->editorID);

        return;
    }

    if (msg->type == EditorIDMapper::kMessage_ReverseQuery)
    {
        if (msg->dataLen != sizeof(EditorIDMapper::QueryData))
            return;

        auto* data =
            static_cast<EditorIDMapper::QueryData*>(msg->data);

        data->editorID =
            g_editorIDMap.ReverseLookup(data->formID);

        return;
    }

    if (msg->type == EditorIDMapper::kMessage_RequestReady)
    {
        if (EditorIDMapper::IsReady())
        {

            g_msgIntfc->Dispatch(
                g_pluginHandle,
                EditorIDMapper::kMessage_Ready,
                nullptr,
                0,
                nullptr
            );
        }
        return;
    }
    if (msg->type == EditorIDMapper::kMessage_RequestREID)
    {
        EditorIDMapper::REIDInteropData* Data = (EditorIDMapper::REIDInteropData*)msg->data;

        if (Data)
        {
            const char* EditorID = g_editorIDMap.ReverseLookup(Data->FormID);
            if (EditorID)
            {
                Data->HasEditorID = true;
                strcpy_s(Data->EditorIDBuffer, Data->kBufferSize, EditorID);
            }
            else
            {
                Data->HasEditorID = false;
            }
        }
        return;
    }
}

void MessageHandlerOBSE(OBSEMessagingInterface::Message* msg)
{

    if (!msg)
        return;

    if (msg->type == OBSEMessagingInterface::kMessage_GameInitialized)
    {
        _MESSAGE("EditorIDMapper: broadcasting ready (%u entries)",
            g_editorIDMap.Size());

        g_msgIntfc->Dispatch(g_pluginHandle,
            EditorIDMapper::kMessage_Ready,
            nullptr,
            0,
            nullptr);

        g_msgIntfc->RegisterListener(g_pluginHandle, nullptr, MessageHandler);
    }
    if (msg->type == OBSEMessagingInterface::kMessage_PostPostLoad)
    {
        EditorIDMap::InstallWeatherEDIDStub();
    }
}

extern "C"
{

    bool OBSEPlugin_Query(const OBSEInterface* obse, PluginInfo* info)
    {
        _MESSAGE("EditorIDMapper Query");

        info->infoVersion = PluginInfo::kInfoVersion;

        g_pluginHandle = obse->GetPluginHandle();
        info->name = "REID";
        info->version = 1;

        if (obse->isEditor)
            return true;

        if (obse->obseVersion < OBSE_VERSION_INTEGER)
            return false;

        if (obse->oblivionVersion != OBLIVION_VERSION)
            return false;
        EditorIDMapper_Install();

        if (obse->isEditor)
        {
            _MESSAGE("EditorIDMapper: running in editor mode, skipping runtime initialization");
            _MESSAGE("EditorIDMapper loaded successfully");
            return true;
        }

        g_scriptIntfc = (OBSEScriptInterface*)obse->QueryInterface(kInterface_Script);
        if (!g_scriptIntfc)
        {
            _ERROR("EditorIDMapper: script interface not found");
            return false;
        }
        g_strVarIntfc = (OBSEStringVarInterface*)obse->QueryInterface(kInterface_StringVar);
        if (!g_strVarIntfc)
        {
            _ERROR("EditorIDMapper: string var interface not found");
            return false;
        }

        g_msgIntfc = (OBSEMessagingInterface*)obse->QueryInterface(kInterface_Messaging);
        if (!g_msgIntfc)
        {
            _ERROR("EditorIDMapper: messaging interface not found");
            return false;
        }
        g_msgIntfc->RegisterListener(g_pluginHandle, "OBSE", MessageHandlerOBSE);

        return true;
    }

    bool OBSEPlugin_Load(const OBSEInterface* obse)
    {
        _MESSAGE("EditorIDMapper Load");

        obse->SetOpcodeBase(0x2740);
        obse->RegisterTypedCommand(&kCommandInfo_GetRuntimeEditorID, kRetnType_String);
        obse->RegisterTypedCommand(&kCommandInfo_GetRuntimeEditorIDFromString, kRetnType_String);
        obse->RegisterTypedCommand(&kCommandInfo_GetRuntimeForm, kRetnType_Form);


        EditorIDMapper::Init(g_msgIntfc, g_pluginHandle);

        _MESSAGE("EditorIDMapper loaded successfully");

        return true;
    }

}