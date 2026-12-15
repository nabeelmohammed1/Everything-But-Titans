#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"

class FGASExtendedEditorModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

	/** Name of the nomad tab that hosts the GAS Debugger. */
	static const FName GasDebuggerTabName;

private:
	void RegisterMenus();
};
