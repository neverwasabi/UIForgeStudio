// Open-source under the MIT License. See LICENSE.

#pragma once

#include "CoreMinimal.h"
#include "IDetailCustomization.h"

class IDetailLayoutBuilder;

/**
 * Details panel customization for UUIForgeThemeDataAsset providing a one-click
 * "Open Live Theme Preview" launcher and automatic sync with the open Live Preview tab.
 */
class FUIForgeThemeDetailsCustomization : public IDetailCustomization
{
public:
	static TSharedRef<IDetailCustomization> MakeInstance();
	virtual void CustomizeDetails(IDetailLayoutBuilder& DetailBuilder) override;
};
