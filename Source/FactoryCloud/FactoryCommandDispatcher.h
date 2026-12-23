#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

/** 解析官方前端 emitCommand 发来的 Command=51 [string] JSON，并做白名单校验。 */
class FFactoryCommandDispatcher
{
public:
    static bool Parse(const FString& Json, TSharedPtr<FJsonObject>& OutCommand, FString& OutError);
};
