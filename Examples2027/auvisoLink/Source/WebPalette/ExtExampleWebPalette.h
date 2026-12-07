#pragma once
// auviso Link – Web-Palette, Menübefehl und Änderungs-Benachrichtigung (Vectorworks SDK 2027)
// Aufbau nach dem offiziellen SDK-Beispiel "WebPaletteExample" (VectorworksDeveloper/SDKExamples).

#include "AuvisoLinkCore.h"

namespace WebPalette
{
	using namespace VectorWorks::Extension;
	using namespace VWFC::PluginSupport;

	auviso::LinkCore& Link();      // eine Instanz für das ganze Plug-in

	// --------------------------------------------------------------------------------------------------------
	// JavaScript der Palette -> C++ (vwAPI.tick / vwAPI.setPaused / vwAPI.status)
	class CPaletteJSProvider : public VWExtensionPaletteJSProvider
	{
	public:
		CPaletteJSProvider(IVWUnknown* parent);
		virtual ~CPaletteJSProvider();

		virtual void OnInit(IInitContext* context);

		DEFINE_WebPalette_DISPATCH_MAP;

	private:
		void	OnTick(const TXString& objName, const TXString& functionName, const std::vector<nlohmann::json>& args, VectorWorks::UI::IJSFunctionCallbackContext* context);
		void	OnSetPaused(const TXString& objName, const TXString& functionName, const std::vector<nlohmann::json>& args, VectorWorks::UI::IJSFunctionCallbackContext* context);
		void	OnStatus(const TXString& objName, const TXString& functionName, const std::vector<nlohmann::json>& args, VectorWorks::UI::IJSFunctionCallbackContext* context);
		void	OnSyncNow(const TXString& objName, const TXString& functionName, const std::vector<nlohmann::json>& args, VectorWorks::UI::IJSFunctionCallbackContext* context);
		void	OnCall(const TXString& objName, const TXString& functionName, const std::vector<nlohmann::json>& args, VectorWorks::UI::IJSFunctionCallbackContext* context);
	};

	// --------------------------------------------------------------------------------------------------------
	// {4F3C6830-9560-4FF8-A99F-8A64656166D9}
	static const VWIID IID_UpdateSupport = { 0x4f3c6830, 0x9560, 0x4ff8, { 0xa9, 0x9f, 0x8a, 0x64, 0x65, 0x61, 0x66, 0xd9 } };

	// Vectorworks -> Plug-in: Zeichnung, Auswahl oder Dokument geändert -> Stand neu an die App
	class CUpdateSupport : public VCOMImmediateImpl<IObjUpdateSupport>
	{
	public:
				CUpdateSupport(CallBackPtr);
		virtual ~CUpdateSupport();

	public:
		virtual void VCOM_CALLTYPE	Init(IObjUpdateSupportContext* context);
		virtual void VCOM_CALLTYPE	OnNotification(IObjUpdateSupportContext* context);
	};

	// --------------------------------------------------------------------------------------------------------
	class CExtAuvisoLinkPalette : public VWExtensionWebPalette
	{
		DEFINE_VWPaletteExtension;
	public:
		CExtAuvisoLinkPalette(CallBackPtr);
		virtual ~CExtAuvisoLinkPalette();

		virtual void		DefineSinks() override;
		virtual TXString	GetTitle() override;
		virtual bool		GetInitialSize(ViewCoord& outCX, ViewCoord& outCY) override;
		virtual bool		GetMinimalSize(ViewCoord& outCX, ViewCoord& outCY) override;
		virtual TXString	VCOM_CALLTYPE	GetInitialURL() override;
	};

	// Menübefehl "auviso Link": Palette ein-/ausblenden
	class CExtMenuShowauvisoLink_EventSink : public VWMenu_EventSink
	{
	public:
							CExtMenuShowauvisoLink_EventSink(IVWUnknown* parent);
		virtual				~CExtMenuShowauvisoLink_EventSink();
		virtual void		DoInterface();
	};

	class CExtMenuShowauvisoLink : public VWExtensionMenu
	{
		DEFINE_VWMenuExtension;
	public:
										CExtMenuShowauvisoLink(CallBackPtr cbp);
		virtual							~CExtMenuShowauvisoLink();
	};
}
