//
//	auvisoLink_ModuleMain.cpp – Einstiegspunkt des Plug-ins (Vectorworks SDK 2026)
//

#include "StdAfx.h"

#include "WebPalette/ExtExampleWebPalette.h"

const char * DefaultPluginVWRIdentifier() { return "auvisoLink"; }

// SDK-Version, gegen die das Plug-in gebaut wurde
extern "C" Sint32 GS_EXTERNAL_ENTRY plugin_module_ver() { return SDK_VERSION; }

extern "C" Sint32 GS_EXTERNAL_ENTRY plugin_module_main(Sint32 action, void* moduleInfo, const VWIID& iid, IVWUnknown*& inOutInterface, CallBackPtr cbp)
{
	::GS_InitializeVCOM( cbp );

	Sint32	reply	= 0L;

	using namespace VWFC::PluginSupport;

	REGISTER_Extension<WebPalette::CExtAuvisoLinkPalette>( GROUPID_ExtensionWebPalettes, action, moduleInfo, iid, inOutInterface, cbp, reply );
	REGISTER_Extension<WebPalette::CExtMenuShowauvisoLink>( GROUPID_ExtensionMenu, action, moduleInfo, iid, inOutInterface, cbp, reply );
	REGISTER_Interface<WebPalette::CUpdateSupport>( GROUPID_ObjUpdateSupport, WebPalette::IID_UpdateSupport, action, moduleInfo, iid, inOutInterface, cbp, reply );

	return reply;
}
