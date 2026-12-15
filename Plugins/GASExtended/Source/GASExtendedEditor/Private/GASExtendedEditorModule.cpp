#include "GASExtendedEditorModule.h"

#include "SGasDebuggerTab.h"
#include "ToolMenus.h"
#include "Framework/Docking/TabManager.h"
#include "Widgets/Docking/SDockTab.h"

#define LOCTEXT_NAMESPACE "GASExtended"

const FName FGASExtendedEditorModule::GasDebuggerTabName(TEXT("GASDebugger"));

void FGASExtendedEditorModule::StartupModule()
{
	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(GasDebuggerTabName,
		FOnSpawnTab::CreateLambda([](const FSpawnTabArgs&)
		{
			return SNew(SDockTab)
				.TabRole(ETabRole::NomadTab)
				[
					SNew(SGasDebuggerTab)
				];
		}))
		.SetDisplayName(LOCTEXT("TabTitle", "GAS Debugger"))
		.SetTooltipText(LOCTEXT("TabTooltip", "Inspect Gameplay Ability System state during Play In Editor."))
		.SetMenuType(ETabSpawnerMenuType::Hidden);

	UToolMenus::RegisterStartupCallback(
		FSimpleMulticastDelegate::FDelegate::CreateRaw(this, &FGASExtendedEditorModule::RegisterMenus));
}

void FGASExtendedEditorModule::ShutdownModule()
{
	if (UObjectInitialized())
	{
		UToolMenus::UnRegisterStartupCallback(this);
		UToolMenus::UnregisterOwner(this);
	}

	if (FSlateApplication::IsInitialized())
	{
		FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(GasDebuggerTabName);
	}
}

void FGASExtendedEditorModule::RegisterMenus()
{
	FToolMenuOwnerScoped OwnerScoped(this);

	UToolMenu* MainMenu = UToolMenus::Get()->ExtendMenu("LevelEditor.MainMenu");
	if (!MainMenu)
	{
		return;
	}

	UToolMenu* GasMenu = MainMenu->AddSubMenu(
		FToolMenuOwner(this),
		NAME_None,
		"GASExtended",
		LOCTEXT("MenuLabel", "GAS Extended"),
		LOCTEXT("MenuTooltip", "Gameplay Ability System tools"));

	if (!GasMenu)
	{
		return;
	}

	FToolMenuSection& Section = GasMenu->AddSection("GASExtendedTools", LOCTEXT("ToolsSection", "Tools"));
	Section.AddMenuEntry(
		"OpenGasDebugger",
		LOCTEXT("OpenDebugger", "GAS Debugger"),
		LOCTEXT("OpenDebuggerTooltip", "Open the read-only GAS Debugger for inspecting ability system components in PIE."),
		FSlateIcon(),
		FUIAction(FExecuteAction::CreateLambda([]
		{
			FGlobalTabmanager::Get()->TryInvokeTab(GasDebuggerTabName);
		})));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FGASExtendedEditorModule, GASExtendedEditor)
