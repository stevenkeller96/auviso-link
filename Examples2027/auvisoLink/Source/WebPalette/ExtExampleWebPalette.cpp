#include "StdAfx.h"

#include "ExtExampleWebPalette.h"

// auviso Link – SDK 2027
//
// Ablauf (alles im Hauptthread von Vectorworks):
//   1. Die Palette "auviso Link" läuft wie jede andere Palette nebenbei; man kann normal weiterzeichnen.
//   2. Ihr JavaScript ruft alle 300 ms vwAPI.tick() auf. AddFunctionPromiseSync sorgt dafür, dass OnTick
//      im Hauptthread läuft und das SDK benutzen darf.
//   3. OnTick fragt LinkCore: liegen Befehle der App in ~/auviso-link/inbox, oder hat sich die Zeichnung
//      geändert (CUpdateSupport)? Nur dann wird die Python-Engine gestartet:
//          auviso_Spotlight_Tools.link_tick("plugin")
//      Die ganze Tool-Logik bleibt in Python. Der Heartbeat für die App kommt direkt aus C++.
//   4. "Hülle": Die Oberfläche der Palette wird – wenn vorhanden – aus ~/auviso-link/palette/index.html
//      geladen (vom auviso Update befüllt, ohne Neustart austauschbar). vwAPI.call(name, args) ruft
//      beliebige Python-Funktionen palette_<name> auf. Neue Funktionen brauchen so kein neues Plug-in.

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

static const char* kPyCall =
	"import builtins, sys, vs, traceback, os, json\n"
	"_d = os.path.join(os.path.expanduser('~'), 'auviso-link')\n"
	"try:\n"
	"    [sys.path.append(p) for p in (vs.GetFolderPath(-3), vs.GetFolderPath(3)) if p and p not in sys.path]\n"
	"    builtins.AUVISO_IMPORT = True\n"
	"    import auviso_Spotlight_Tools as _auviso\n"
	"    _auviso.palette_call_file()\n"
	"except Exception:\n"
	"    try:\n"
	"        with open(os.path.join(_d, 'palette_call_out.json'), 'w', encoding='utf-8') as _f:\n"
	"            json.dump({'ok': False, 'error': traceback.format_exc()}, _f)\n"
	"    except Exception:\n"
	"        pass\n";

static bool RunPython(const char* code)
{
	using namespace VectorWorks::Scripting;
	IPythonScriptEnginePtr engine( IID_PythonScriptEngine );
	if ( ! engine )
		return false;
	Boolean on = true;
	gSDK->SetProgramVariable( varPersistentPythonEngine, &on );
	if ( engine->ScriptContext_Begin( TXString( code ) ) != kVCOMError_NoError )
		return false;
	return engine->ScriptContext_Run() == kVCOMError_NoError;
}

static std::filesystem::path ExternalPalette()
{
	return std::filesystem::path( auviso::LinkCore::linkDir() ) / "palette" / "index.html";
}

static long long ExternalPaletteStamp()
{
	std::error_code ec;
	const auto p = ExternalPalette();
	if ( ! std::filesystem::exists( p, ec ) )
		return 0;
	const auto t = std::filesystem::last_write_time( p, ec );
	return ec ? 0 : (long long) t.time_since_epoch().count();
}

static std::string UrlEncode(const std::string& s, bool keepPath)
{
	static const char* hex = "0123456789ABCDEF";
	std::string out;
	for ( unsigned char c : s )
	{
		if ( isalnum( c ) || c == '-' || c == '_' || c == '.' || c == '~' || ( keepPath && ( c == '/' || c == ':' ) ) )
			out += (char) c;
		else
		{
			out += '%';
			out += hex[ c >> 4 ];
			out += hex[ c & 15 ];
		}
	}
	return out;
}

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
// Mac: eigener Takt. Vectorworks blendet auf dem Mac seine Paletten aus, sobald ein anderes Programm vorne ist
// (z. B. die auviso App) – dann ruft das JavaScript der Palette tick() nicht mehr auf und Befehle bleiben liegen.
// Ein CFRunLoop-Timer im Hauptthread übernimmt den Takt (nur im normalen Ereignis-Modus: nie während Dialogen
// oder Werkzeug-Aktionen) und App Nap wird für Vectorworks ausgeschaltet, damit der Timer nicht gedrosselt wird.
static bool sTickBusy = false;

static void TickNow()
{
	if ( sTickBusy )
		return;
	sTickBusy = true;
	if ( Link().shouldTick() )
	{
		RunPythonTick();
		Link().noteTick( "" );
	}
	sTickBusy = false;
}

#if defined(__APPLE__)
#include <CoreFoundation/CoreFoundation.h>
#include <objc/runtime.h>
#include <objc/message.h>

static void MacTimerCallback(CFRunLoopTimerRef, void*)
{
	TickNow();
}

static void StartMacTimer()
{
	static CFRunLoopTimerRef sTimer = nullptr;
	if ( sTimer )
		return;
	sTimer = CFRunLoopTimerCreate( kCFAllocatorDefault, CFAbsoluteTimeGetCurrent() + 1.0, 0.4, 0, 0, MacTimerCallback, nullptr );
	if ( sTimer )
		CFRunLoopAddTimer( CFRunLoopGetMain(), sTimer, kCFRunLoopDefaultMode );

	// [[NSProcessInfo processInfo] beginActivityWithOptions:NSActivityUserInitiatedAllowingIdleSystemSleep reason:@"auviso Link"]
	Class cls = objc_getClass( "NSProcessInfo" );
	if ( cls )
	{
		id info = ((id (*)(id, SEL)) objc_msgSend)( (id) cls, sel_registerName( "processInfo" ) );
		if ( info )
		{
			const unsigned long long opts = 0x00FFFFFFULL & ~(1ULL << 20);
			id act = ((id (*)(id, SEL, unsigned long long, id)) objc_msgSend)( info, sel_registerName( "beginActivityWithOptions:reason:" ),
																				 opts, (id) CFSTR( "auviso Link: Abgleich mit der auviso App" ) );
			if ( act )
				CFRetain( (CFTypeRef) act );
		}
	}
}
#else
static void StartMacTimer() {}
#endif

// --------------------------------------------------------------------------------------------------------
BEGIN_WebPalette_DISPATCH_MAP(CPaletteJSProvider)
ADD_WebPalette_FUNCTION( "tick", OnTick )
ADD_WebPalette_FUNCTION( "setPaused", OnSetPaused )
ADD_WebPalette_FUNCTION( "status", OnStatus )
ADD_WebPalette_FUNCTION( "syncNow", OnSyncNow )
ADD_WebPalette_FUNCTION( "call", OnCall )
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
	context->AddFunctionPromiseSync( "vwAPI.call" );

	if ( ! Link().running() )
		Link().start();
	StartMacTimer();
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
	j["uiStamp"]	= ExternalPaletteStamp();
	j["shell"]		= 2;	// Version der Hülle (Funktionen tick/status/setPaused/syncNow/call)
	return j;
}

void CPaletteJSProvider::OnTick(const TXString& objName, const TXString& functionName, const std::vector<nlohmann::json>& args, VectorWorks::UI::IJSFunctionCallbackContext* context)
{
	bool ran = false, ok = true;
	if ( ! sTickBusy && Link().shouldTick() )
	{
		sTickBusy = true;
		ran = true;
		ok = RunPythonTick();
		Link().noteTick( "" );
		sTickBusy = false;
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

// vwAPI.call(name, args): Python palette_<name>(args) – Ein-/Ausgabe über JSON-Dateien im Link-Ordner
void CPaletteJSProvider::OnCall(const TXString& objName, const TXString& functionName, const std::vector<nlohmann::json>& args, VectorWorks::UI::IJSFunctionCallbackContext* context)
{
	const std::filesystem::path dir( auviso::LinkCore::linkDir() );
	const auto in = dir / "palette_call_in.json";
	const auto out = dir / "palette_call_out.json";
	std::error_code ec;
	std::filesystem::create_directories( dir, ec );
	std::filesystem::remove( out, ec );

	nlohmann::json req;
	req["name"] = ( ! args.empty() && args[0].is_string() ) ? args[0].get<std::string>() : std::string();
	req["args"] = args.size() > 1 ? args[1] : nlohmann::json::object();
	{
		std::ofstream f( in, std::ios::binary );
		f << req.dump();
	}

	nlohmann::json res;
	if ( RunPython( kPyCall ) )
	{
		std::ifstream f( out, std::ios::binary );
		if ( f )
		{
			try { f >> res; }
			catch ( ... ) { res = nlohmann::json{ { "ok", false }, { "error", "Antwort von Python unlesbar" } }; }
		}
		else
			res = nlohmann::json{ { "ok", false }, { "error", "Keine Antwort von Python" } };
	}
	else
		res = nlohmann::json{ { "ok", false }, { "error", "Python-Engine nicht verfuegbar" } };
	context->Resolve( res );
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
	// Eingebaut: html/index.html aus den Ressourcen (auvisoLink.vwr) des Plug-ins
	const TXString builtin = VWFC::PluginSupport::GetStandardURL( "html", "index.html" );

	// Aktualisierbar: ~/auviso-link/palette/index.html (ausser es liegt dort eine Datei "AUS").
	// Findet die Seite dort vwAPI nicht, springt sie selbst auf die eingebaute Seite zurück (?builtin=...).
	std::error_code ec;
	const auto ext = ExternalPalette();
	if ( std::filesystem::exists( ext, ec ) && ! std::filesystem::exists( ext.parent_path() / "AUS", ec ) )
	{
		std::string p = ext.generic_string();
		if ( ! p.empty() && p[0] == '/' )
			p.erase( 0, 1 );
		const std::string url = "file:///" + UrlEncode( p, true ) + "?builtin=" + UrlEncode( builtin.GetStdString(), false );
		return TXString( url );
	}
	return builtin;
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
