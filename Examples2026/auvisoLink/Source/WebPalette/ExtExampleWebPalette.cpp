#include "StdAfx.h"

#include "ExtExampleWebPalette.h"

// auviso Link – SDK 2026
//
// Ablauf (alles im Hauptthread von Vectorworks):
//   1. Die Palette "auviso Link" läuft wie jede andere Palette nebenbei; man kann normal weiterzeichnen.
//   2. Ihr JavaScript ruft alle 300 ms vwAPI.tick() auf. AddFunctionPromiseSync sorgt dafür, dass OnTick
//      im Hauptthread läuft und das SDK benutzen darf.
//   3. OnTick fragt LinkCore: liegen Befehle der App in ~/auviso-link/inbox, oder hat sich die Zeichnung
//      geändert (CUpdateSupport)? Nur dann wird die Python-Engine gestartet:
//          auviso_Spotlight_Tools.link_tick("plugin")
//      Die ganze Tool-Logik bleibt in Python. Der Heartbeat für die App kommt direkt aus C++.

using namespace WebPalette;

auviso::LinkCore& WebPalette::Link()
{
	static auviso::LinkCore gLink;
	return gLink;
}

static const char* kPyTick =
	"import builtins, sys, vs, traceback, os\n"
	"try:\n"
	"    [sys.path.append(p) for p in (vs.GetFolderPath(-3), vs.GetFolderPath(3)) if p and p not in sys.path]\n"
	"    builtins.AUVISO_IMPORT = True\n"
	"    import auviso_Spotlight_Tools as _auviso\n"
	"    _auviso.link_tick('plugin')\n"
	"except Exception:\n"
	"    try:\n"
	"        with open(os.path.join(os.path.expanduser('~'), 'auviso-link', 'plugin_error.txt'), 'w', encoding='utf-8') as _f:\n"
	"            _f.write(traceback.format_exc())\n"
	"    except Exception:\n"
	"        pass\n";

static bool RunPythonTick()
{
	using namespace VectorWorks::Scripting;
	IPythonScriptEnginePtr engine( IID_PythonScriptEngine );
	if ( ! engine )
		return false;

	static bool sPersistent = false;
	if ( ! sPersistent )
	{
		// gleiche Python-Engine für alle Aufrufe (schneller, kein Py_Initialize/Py_Finalize pro Takt)
		Boolean on = true;
		gSDK->SetProgramVariable( varPersistentPythonEngine, &on );
		sPersistent = true;
	}

	if ( engine->ScriptContext_Begin( TXString( kPyTick ) ) != kVCOMError_NoError )
		return false;
	return engine->ScriptContext_Run() == kVCOMError_NoError;
}

// --------------------------------------------------------------------------------------------------------
BEGIN_WebPalette_DISPATCH_MAP(CPaletteJSProvider)
ADD_WebPalette_FUNCTION( "tick", OnTick )
ADD_WebPalette_FUNCTION( "setPaused", OnSetPaused )
ADD_WebPalette_FUNCTION( "status", OnStatus )
ADD_WebPalette_FUNCTION( "syncNow", OnSyncNow )
END_WebPalette_DISPATCH_MAP

CPaletteJSProvider::CPaletteJSProvider( IVWUnknown* parent )
	: VWExtensionPaletteJSProvider( parent )
{
}

CPaletteJSProvider::~CPaletteJSProvider()
{
}

void CPaletteJSProvider::OnInit(IInitContext* context)
{
	fWebFrame = context->GetWebFrame();
	context->AddReourceAccessFunction( "vwAPI", DefaultPluginVWRIdentifier() );

	// *Sync = läuft im Hauptthread und darf das SDK benutzen (siehe SDK-Beispiel)
	context->AddFunctionPromiseSync( "vwAPI.tick" );
	context->AddFunctionPromiseSync( "vwAPI.setPaused" );
	context->AddFunctionPromiseSync( "vwAPI.status" );
	context->AddFunctionPromiseSync( "vwAPI.syncNow" );

	if ( ! Link().running() )
		Link().start();
}

static nlohmann::json StatusJson(bool ranPython, bool ok)
{
	nlohmann::json j;
	j["running"]	= Link().running();
	j["paused"]		= Link().paused();
	j["ticks"]		= Link().ticks();
	j["ran"]		= ranPython;
	j["ok"]			= ok;
	j["dir"]		= auviso::LinkCore::linkDir();
	return j;
}

void CPaletteJSProvider::OnTick(const TXString& objName, const TXString& functionName, const std::vector<nlohmann::json>& args, VectorWorks::UI::IJSFunctionCallbackContext* context)
{
	bool ran = false, ok = true;
	if ( Link().shouldTick() )
	{
		ran = true;
		ok = RunPythonTick();
		Link().noteTick( "" );
	}
	context->Resolve( StatusJson( ran, ok ) );
}

void CPaletteJSProvider::OnSyncNow(const TXString& objName, const TXString& functionName, const std::vector<nlohmann::json>& args, VectorWorks::UI::IJSFunctionCallbackContext* context)
{
	bool ok = RunPythonTick();
	Link().noteTick( "" );
	context->Resolve( StatusJson( true, ok ) );
}

void CPaletteJSProvider::OnSetPaused(const TXString& objName, const TXString& functionName, const std::vector<nlohmann::json>& args, VectorWorks::UI::IJSFunctionCallbackContext* context)
{
	Link().setPaused( ! args.empty() && args[0].is_boolean() && args[0].get<bool>() );
	Link().writeHeartbeat( Link().paused() ? "paused" : "plugin" );
	context->Resolve( StatusJson( false, true ) );
}

void CPaletteJSProvider::OnStatus(const TXString& objName, const TXString& functionName, const std::vector<nlohmann::json>& args, VectorWorks::UI::IJSFunctionCallbackContext* context)
{
	context->Resolve( StatusJson( false, true ) );
}

// --------------------------------------------------------------------------------------------------------
CUpdateSupport::CUpdateSupport(CallBackPtr)
{
}

CUpdateSupport::~CUpdateSupport()
{
}

void CUpdateSupport::Init(IObjUpdateSupportContext* context)
{
	context->AcceptNotification( kNotifyEditChange );
	context->AcceptNotification( kNotifySelChange );
	context->AcceptNotification( kNotifyDocChange );
	context->AcceptNotification( kNotifyLayerChange );
	context->AcceptNotification( kNotifyClassChange );
	context->AcceptNotification( kNotifyRecordAttached );
	context->AcceptNotification( kNotifyRecordDetached );
}

void CUpdateSupport::OnNotification(IObjUpdateSupportContext* context)
{
	// Nur merken – der Takt der Palette führt den Abgleich entprellt aus.
	Link().markDirty();
}

// --------------------------------------------------------------------------------------------------------
CExtAuvisoLinkPalette::CExtAuvisoLinkPalette(CallBackPtr)
{
}

CExtAuvisoLinkPalette::~CExtAuvisoLinkPalette()
{
}

void CExtAuvisoLinkPalette::DefineSinks()
{
	this->DefineSink<CPaletteJSProvider>( IID_WebJavaScriptProvider );
}

TXString CExtAuvisoLinkPalette::GetTitle()
{
	return TXResStr("ExtauvisoLinkPalette", "paletteName");
}

bool CExtAuvisoLinkPalette::GetInitialSize(ViewCoord& outCX, ViewCoord& outCY)
{
	outCX = 320;
	outCY = 230;
	return true;
}

bool CExtAuvisoLinkPalette::GetMinimalSize(ViewCoord& outCX, ViewCoord& outCY)
{
	outCX = 240;
	outCY = 170;
	return true;
}

TXString CExtAuvisoLinkPalette::GetInitialURL()
{
	// Standard des SDK: html/index.html aus den Ressourcen (auvisoLink.vwr) des Plug-ins
	return VWFC::PluginSupport::GetStandardURL( "html", "index.html" );
}

// --------------------------------------------------------------------------------------------------------
// {1EC37C7C-4481-4890-A9FC-C0D3C4EAB049}
IMPLEMENT_VWPaletteExtension(
	/*Extension class*/	CExtAuvisoLinkPalette,
	/*Universal name*/	"auvisoLinkPalette",
	/*Version*/			1,
	/*UUID*/			0x1ec37c7c, 0x4481, 0x4890, 0xa9, 0xfc, 0xc0, 0xd3, 0xc4, 0xea, 0xb0, 0x49 );

// --------------------------------------------------------------------------------------------------------
static SMenuDef		gMenuDef = {
	/*Needs*/				EMenuEnableFlags::None,
	/*NeedsNot*/			EMenuEnableFlags::None,
	/*Title*/				{"ExtMenuShowauvisoLink", "menu_title"},
	/*Category*/			{"ExtMenuShowauvisoLink", "menu_category"},
	/*HelpText*/			{"ExtMenuShowauvisoLink", "menu_helptext"},
	/*VersionCreated*/		32,
	/*VersoinModified*/		0,
	/*VersoinRetired*/		0,
	/*OverrideHelpID*/		" "
};

// {1C429CD0-4FE4-4EF1-8977-60AED1E156A7}
IMPLEMENT_VWMenuExtension(
	/*Extension class*/	CExtMenuShowauvisoLink,
	/*Event sink*/		CExtMenuShowauvisoLink_EventSink,
	/*Universal name*/	"ExtMenuShowauvisoLink",
	/*Version*/			1,
	/*UUID*/			0x1c429cd0, 0x4fe4, 0x4ef1, 0x89, 0x77, 0x60, 0xae, 0xd1, 0xe1, 0x56, 0xa7 );

CExtMenuShowauvisoLink::CExtMenuShowauvisoLink(CallBackPtr cbp)
	: VWExtensionMenu( cbp, gMenuDef )
{
}

CExtMenuShowauvisoLink::~CExtMenuShowauvisoLink()
{
}

CExtMenuShowauvisoLink_EventSink::CExtMenuShowauvisoLink_EventSink(IVWUnknown* parent)
	: VWMenu_EventSink( parent )
{
}

CExtMenuShowauvisoLink_EventSink::~CExtMenuShowauvisoLink_EventSink()
{
}

void CExtMenuShowauvisoLink_EventSink::DoInterface()
{
	gSDK->SetWebPaletteVisibility( CExtAuvisoLinkPalette::_GetIID(), true );
}
