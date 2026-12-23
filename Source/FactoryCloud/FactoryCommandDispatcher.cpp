// 命令分发：输入来自内网 player，按不可信输入逐字段校验，绝不执行控制台命令。
#include "FactoryCommandDispatcher.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    const TSet<FString> ValidCommands = { TEXT("setCamera"), TEXT("resetCamera"), TEXT("setQuality"), TEXT("setSceneVisible") };
}

bool FFactoryCommandDispatcher::Parse(const FString& Json, TSharedPtr<FJsonObject>& OutCommand, FString& OutError)
{
    const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Json);
    TSharedPtr<FJsonObject> Obj;
    if (!FJsonSerializer::Deserialize(Reader, Obj) || !Obj.IsValid())
    {
        OutError = TEXT("invalid json");
        return false;
    }
    // 官方保留字：像素流模块会把它当作 UE 控制台命令执行，必须拒绝。
    if (Obj->HasField(TEXT("ConsoleCommand")))
    {
        OutError = TEXT("ConsoleCommand is reserved");
        return false;
    }
    FString Cmd;
    if (!Obj->TryGetStringField(TEXT("cmd"), Cmd) || !ValidCommands.Contains(Cmd))
    {
        OutError = TEXT("unknown cmd");
        return false;
    }
    OutCommand = Obj;
    return true;
}
