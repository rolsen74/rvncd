/* SPDX-License-Identifier: GPL-3.0-or-later */

#include "win.h"

#include <stddef.h>

#ifdef HAVE_AMISSL
#define TLS_UNAVAILABLE FALSE
#else
#define TLS_UNAVAILABLE TRUE
#endif
#ifdef HAVE_ZLIB
#define ZLIB_UNAVAILABLE FALSE
#else
#define ZLIB_UNAVAILABLE TRUE
#endif
#ifdef HAVE_JPEG
#define JPEG_UNAVAILABLE (!RFBJPEGAvailable())
#else
#define JPEG_UNAVAILABLE TRUE
#endif

struct FeatureToggle
{
	S32 Id;
	size_t Offset;
};

#define FEATURE_TOGGLE(id, member) {id, offsetof(struct Settings, member)}
static const struct FeatureToggle Toggles[] =
{
	FEATURE_TOGGLE(GID_Protocol_33_Enable, Protocol33),
	FEATURE_TOGGLE(GID_Protocol_37_Enable, Protocol37),
	FEATURE_TOGGLE(GID_Protocol_38_Enable, Protocol38),
	FEATURE_TOGGLE(GID_RequireTLS, RequireTLS),
	FEATURE_TOGGLE(GID_AllowReboot, AllowReboot),
	FEATURE_TOGGLE(GID_AudioSend, AudioSend),
	FEATURE_TOGGLE(GID_AudioReceive, AudioReceive),
	FEATURE_TOGGLE(GID_EncCopyRect, CopyRect),
	FEATURE_TOGGLE(GID_EncHextile, Hextile),
	FEATURE_TOGGLE(GID_EncTRLE, TRLE),
	FEATURE_TOGGLE(GID_EncZRLE, ZRLE),
	FEATURE_TOGGLE(GID_EncTight, Tight),
	FEATURE_TOGGLE(GID_EncTightJPEG, TightJPEG),
	FEATURE_TOGGLE(GID_EncDesktopSize, DesktopSize),
	FEATURE_TOGGLE(GID_EncLastRect, LastRect),
};

struct FeaturePath
{
	S32 Field, Browse;
	size_t Offset;
	const char *Title;
	S32 Drawer;
};

static const struct FeaturePath Paths[] =
{
	{GID_ShareDir, GID_ShareBrowse, offsetof(struct Settings, ShareDir), "Select the shared directory", TRUE},
	{GID_TLSCert, GID_CertBrowse, offsetof(struct Settings, TLSCert), "Select the PEM certificate chain", FALSE},
	{GID_TLSKey, GID_KeyBrowse, offsetof(struct Settings, TLSKey), "Select the PEM private key", FALSE},
};

static Object *Toggle(S32 id, const char *label, U8 value, S32 disabled)
{
	return GUIObjects[id] = NewObject(CheckBoxClass, NULL,
		GA_ID, id, GA_Text, label, GA_RelVerify, TRUE, GA_TabCycle, TRUE,
		GA_Selected, value, GA_Disabled, disabled,
	End;
}

static Object *Hint(const char *text)
{
	return NewObject(ButtonClass, NULL,
		GA_Text, text, GA_ReadOnly, TRUE, BUTTON_Transparent, TRUE,
		BUTTON_BevelStyle, BVS_NONE, BUTTON_Justification, BCJ_LEFT,
	End;
}

static Object *PathField(S32 id, S32 browse, char *path, S32 disabled)
{
	return NewObject(LayoutClass, NULL,
		LAYOUT_Orientation, LAYOUT_ORIENT_HORIZ,
		LAYOUT_AddChild, GUIObjects[id] = NewObject(StringClass, NULL,
			GA_ID, id, GA_Disabled, disabled, GA_RelVerify, TRUE, GA_TabCycle, TRUE,
			STRINGA_MinVisible, 12, STRINGA_MaxChars, MAX_FEATURE_PATH + 1,
			STRINGA_TextVal, path,
		End,
		LAYOUT_AddChild, GUIObjects[browse] = NewObject(ButtonClass, NULL,
			GA_ID, browse, GA_Text, "Browse...", GA_RelVerify, TRUE, GA_Disabled, disabled,
		End,
		CHILD_WeightedWidth, 0,
	End;
}

Object *Server_ProtocolControls(struct Config *cfg)
{
	struct Settings *settings = &cfg->cfg_Disk_Settings;
	return NewObject(LayoutClass, NULL,
		LAYOUT_Orientation, LAYOUT_ORIENT_HORIZ,
		LAYOUT_BevelStyle, BVS_GROUP, LAYOUT_Label, "Protocol versions",
		LAYOUT_AddChild, Toggle(GID_Protocol_33_Enable, "RFB 3.3", settings->Protocol33, FALSE),
		LAYOUT_AddChild, Toggle(GID_Protocol_37_Enable, "RFB 3.7", settings->Protocol37, FALSE),
		LAYOUT_AddChild, Toggle(GID_Protocol_38_Enable, "RFB 3.8", settings->Protocol38, FALSE),
	End;
}

Object *Page_Access(struct Config *cfg)
{
	struct Settings *settings = &cfg->cfg_Disk_Settings;
	return NewObject(LayoutClass, NULL,
		LAYOUT_Orientation, LAYOUT_ORIENT_VERT,
		LAYOUT_AddChild, NewObject(LayoutClass, NULL,
			LAYOUT_Orientation, LAYOUT_ORIENT_VERT,
			LAYOUT_BevelStyle, BVS_GROUP, LAYOUT_Label, "Connection security",
			LAYOUT_AddChild, Toggle(GID_RequireTLS, "Require VeNCrypt TLS", settings->RequireTLS,
				TLS_UNAVAILABLE && !settings->RequireTLS),
			LAYOUT_AddChild, PathField(GID_TLSCert, GID_CertBrowse, settings->TLSCert, TLS_UNAVAILABLE),
			CHILD_Label, NewObject(LabelClass, NULL, LABEL_Text, "Certificate chain", End,
			LAYOUT_AddChild, PathField(GID_TLSKey, GID_KeyBrowse, settings->TLSKey, TLS_UNAVAILABLE),
			CHILD_Label, NewObject(LabelClass, NULL, LABEL_Text, "Private key", End,
			#ifdef HAVE_AMISSL
			LAYOUT_AddChild, Hint("TLS requires RFB 3.8 and two PEM files."),
			#endif
		End,
		CHILD_WeightedHeight, 0,
		LAYOUT_AddChild, NewObject(LayoutClass, NULL,
			LAYOUT_Orientation, LAYOUT_ORIENT_VERT,
			LAYOUT_BevelStyle, BVS_GROUP, LAYOUT_Label, "Remote input",
			LAYOUT_AddChild, Toggle(GID_AllowReboot, "Allow remote reboot", settings->AllowReboot, FALSE),
			LAYOUT_AddChild, Hint("Remote reboot requires a server password."),
		End,
		CHILD_WeightedHeight, 0,
		LAYOUT_AddChild, NewObject(LayoutClass, NULL, End,
	End;
}

Object *Page_Media(struct Config *cfg)
{
	struct Settings *settings = &cfg->cfg_Disk_Settings;
	return NewObject(LayoutClass, NULL,
		LAYOUT_Orientation, LAYOUT_ORIENT_VERT,
		LAYOUT_AddChild, NewObject(LayoutClass, NULL,
			LAYOUT_Orientation, LAYOUT_ORIENT_VERT,
			LAYOUT_BevelStyle, BVS_GROUP, LAYOUT_Label, "File sharing",
			LAYOUT_AddChild, PathField(GID_ShareDir, GID_ShareBrowse, settings->ShareDir, FALSE),
			CHILD_Label, NewObject(LabelClass, NULL, LABEL_Text, "Shared directory", End,
			LAYOUT_AddChild, Hint("Leave blank to disable. Sharing requires a server password."),
		End,
		CHILD_WeightedHeight, 0,
		LAYOUT_AddChild, NewObject(LayoutClass, NULL,
			LAYOUT_Orientation, LAYOUT_ORIENT_VERT,
			LAYOUT_BevelStyle, BVS_GROUP, LAYOUT_Label, "Audio",
			LAYOUT_AddChild, Toggle(GID_AudioSend, "Send server audio input", settings->AudioSend, FALSE),
			LAYOUT_AddChild, Toggle(GID_AudioReceive, "Play audio from the viewer", settings->AudioReceive, FALSE),
			LAYOUT_AddChild, Hint("USB2 audio first, then AHI unit 0."),
		End,
		CHILD_WeightedHeight, 0,
		LAYOUT_AddChild, Hint("File sharing and audio require rVNCc and RFB 3.8."),
		CHILD_WeightedHeight, 0,
		LAYOUT_AddChild, NewObject(LayoutClass, NULL, End,
	End;
}

Object *Page_Framebuffer(struct Config *cfg)
{
	struct Settings *settings = &cfg->cfg_Disk_Settings;
	return NewObject(LayoutClass, NULL,
		LAYOUT_Orientation, LAYOUT_ORIENT_VERT,
		LAYOUT_AddChild, NewObject(LayoutClass, NULL,
			LAYOUT_Orientation, LAYOUT_ORIENT_HORIZ,
			LAYOUT_AddChild, NewObject(LayoutClass, NULL,
				LAYOUT_Orientation, LAYOUT_ORIENT_VERT,
				LAYOUT_BevelStyle, BVS_GROUP, LAYOUT_Label, "Encodings",
				LAYOUT_AddChild, Toggle(GID_Support_RRE, "RRE", settings->RRE, FALSE),
				LAYOUT_AddChild, Toggle(GID_EncCopyRect, "CopyRect", settings->CopyRect, FALSE),
				LAYOUT_AddChild, Toggle(GID_EncHextile, "Hextile", settings->Hextile, FALSE),
				LAYOUT_AddChild, Toggle(GID_Support_ZLib, "Zlib", settings->ZLib, ZLIB_UNAVAILABLE),
				LAYOUT_AddChild, Toggle(GID_EncTRLE, "TRLE", settings->TRLE, FALSE),
				LAYOUT_AddChild, Toggle(GID_EncZRLE, "ZRLE", settings->ZRLE, ZLIB_UNAVAILABLE),
				LAYOUT_AddChild, Toggle(GID_EncTight, "Tight", settings->Tight, ZLIB_UNAVAILABLE),
				LAYOUT_AddChild, Toggle(GID_EncTightJPEG, "JPEG in Tight", settings->TightJPEG, JPEG_UNAVAILABLE),
			End,
			LAYOUT_AddChild, NewObject(LayoutClass, NULL,
				LAYOUT_Orientation, LAYOUT_ORIENT_VERT,
				LAYOUT_BevelStyle, BVS_GROUP, LAYOUT_Label, "Updates",
				LAYOUT_AddChild, Toggle(GID_Support_RichCursor, "Rich Cursor", settings->RichCursor, FALSE),
				LAYOUT_AddChild, Toggle(GID_EncDesktopSize, "DesktopSize", settings->DesktopSize, FALSE),
				LAYOUT_AddChild, Toggle(GID_EncLastRect, "LastRect", settings->LastRect, FALSE),
				LAYOUT_AddChild, Toggle(GID_Follow_Front_Screen, "Follow Front Screen", settings->FollowFrontScreen, FALSE),
				LAYOUT_AddChild, Toggle(GID_Shader_Region_Detect, "Shader Region Detection", settings->ShaderRegionDetect, FALSE),
				LAYOUT_AddChild, NewObject(LayoutClass, NULL, End,
			End,
		End,
		CHILD_WeightedHeight, 0,
		LAYOUT_AddChild, Hint(ZLIB_UNAVAILABLE ? "Zlib, ZRLE and Tight require a build with ZLIB=1."
			: "ZRLE and Tight use Zlib. Raw is always available."),
		CHILD_WeightedHeight, 0,
#ifdef HAVE_JPEG
		LAYOUT_AddChild, Hint(JPEG_UNAVAILABLE
			? "JPEG in Tight requires jpeg.library and z.library."
			: "JPEG in Tight uses jpeg.library."),
		CHILD_WeightedHeight, 0,
#else
		LAYOUT_AddChild, Hint("JPEG in Tight requires an AmigaOS 4 build with ZLIB=1."),
		CHILD_WeightedHeight, 0,
#endif
		LAYOUT_AddChild, NewObject(LayoutClass, NULL, End,
	End;
}

static void CopyPath(char *target, const char *path)
{
	size_t length = path ? MIN(strlen(path), MAX_FEATURE_PATH) : 0;
	if (length)
		memmove(target, path, length);
	memset(target + length, 0, MAX_FEATURE_PATH + 1 - length);
}

void Page_Commit_FeaturePaths(struct Config *cfg)
{
	struct Settings *settings = &cfg->cfg_Disk_Settings;
	for (unsigned int i = 0; i < sizeof(Paths) / sizeof(Paths[0]); ++i)
	{
		STR text = NULL;
		const struct FeaturePath *path = &Paths[i];
		if (GUIObjects[path->Field] && GetAttrs(GUIObjects[path->Field], STRINGA_TextVal, &text, TAG_END))
			CopyPath((char *)settings + path->Offset, text);
	}
}

static void BrowsePath(struct Config *cfg, const struct FeaturePath *path)
{
	struct FileRequester *request = AllocAslRequestTags(ASL_FileRequest, TAG_END);
	if (!request)
		return;

	if (AslRequestTags(request,
		ASLFR_TitleText, path->Title,
		ASLFR_Window, cfg->cfg_WinData[WIN_Main].WindowAdr,
		ASLFR_DrawersOnly, path->Drawer,
		TAG_END))
	{
		const char *drawer = request->fr_Drawer;
		char value[MAX_FEATURE_PATH + 1];
		if (drawer && strlen(drawer) <= MAX_FEATURE_PATH)
		{
			strcpy(value, drawer);
			if (path->Drawer || (request->fr_File && request->fr_File[0] &&
			    AddPart(value, request->fr_File, sizeof(value))))
			{
				BPTR lock = Lock(value[0] ? value : "PROGDIR:", SHARED_LOCK);
				if (lock)
				{
					if (NameFromLock(lock, value, sizeof(value)))
					{
						CopyPath((char *)&cfg->cfg_Disk_Settings + path->Offset, value);
						mySetTags(cfg, GUIObjects[path->Field], STRINGA_TextVal, value, TAG_END);
					}
					UnLock(lock);
				}
			}
		}
	}
	FreeAslRequest(request);
}

void Page_Handle_Features(struct Config *cfg, S32 id)
{
	for (unsigned int i = 0; i < sizeof(Toggles) / sizeof(Toggles[0]); ++i)
	{
		if (id == Toggles[i].Id)
		{
			ULONG selected = 0;
			GetAttrs(GUIObjects[id], GA_Selected, &selected, TAG_END);
			*((U8 *)&cfg->cfg_Disk_Settings + Toggles[i].Offset) = selected != 0;
#ifndef HAVE_AMISSL
			if (id == GID_RequireTLS && !selected)
				mySetTags(cfg, GUIObjects[id], GA_Disabled, TRUE, TAG_END);
#endif
			break;
		}
	}
	for (unsigned int i = 0; i < sizeof(Paths) / sizeof(Paths[0]); ++i)
	{
		if (id == Paths[i].Browse)
			BrowsePath(cfg, &Paths[i]);
	}
	Page_Commit_FeaturePaths(cfg);
#ifdef DEBUG
	ActiveGUI.Check_Settings(cfg, __FILE__, __LINE__);
#else
	ActiveGUI.Check_Settings(cfg);
#endif
}

void Page_Refresh_Features(struct Config *cfg)
{
	struct Settings *settings = &cfg->cfg_Disk_Settings;
	for (unsigned int i = 0; i < sizeof(Toggles) / sizeof(Toggles[0]); ++i)
		mySetTags(cfg, GUIObjects[Toggles[i].Id], GA_Selected, *((U8 *)settings + Toggles[i].Offset), TAG_END);
	for (unsigned int i = 0; i < sizeof(Paths) / sizeof(Paths[0]); ++i)
		mySetTags(cfg, GUIObjects[Paths[i].Field], STRINGA_TextVal, (char *)settings + Paths[i].Offset, TAG_END);
	mySetTags(cfg, GUIObjects[GID_RequireTLS], GA_Disabled, TLS_UNAVAILABLE && !settings->RequireTLS, TAG_END);
}
