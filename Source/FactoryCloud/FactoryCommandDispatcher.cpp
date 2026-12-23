// 命令分发：输入来自内网 player，按不可信输入逐字段校验，绝不执行控制台命令。
#include "FactoryCommandDispatcher.h"
#include "Containers/StringView.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    const TSet<FString> ValidCommands = { TEXT("setCamera"), TEXT("resetCamera"), TEXT("setQuality"), TEXT("setSceneVisible") };

    // 按 cmd 维护允许字段；未知字段一律拒绝，避免把不可信字段透传给运行时命令。
    TArray<FStringView> AllowedFields(const FString& Cmd)
    {
        TArray<FStringView> Fields;
        Fields.Add(TEXT("cmd"));
        if (Cmd == TEXT("setCamera"))
        {
            Fields.Add(TEXT("streamId"));
            Fields.Add(TEXT("location"));
            Fields.Add(TEXT("rotation"));
            Fields.Add(TEXT("fov"));
        }
        else if (Cmd == TEXT("resetCamera"))
        {
            Fields.Add(TEXT("streamId"));
        }
        else if (Cmd == TEXT("setQuality"))
        {
            Fields.Add(TEXT("quality"));
        }
        else
        {
            Fields.Add(TEXT("tag"));
            Fields.Add(TEXT("visible"));
        }
        return Fields;
    }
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
    // 逐字段核对：5.9 的 Values 键可能是 FSharedString，统一取 FStringView 比较。
    const TArray<FStringView> Fields = AllowedFields(Cmd);
    for (const auto& Field : Obj->Values)
    {
        const FStringView Key = MakeStringView(Field.Key);
        bool bKnown = false;
        for (const FStringView& Allowed : Fields)
        {
            if (Key.Equals(Allowed)) { bKnown = true; break; }
        }
        if (!bKnown)
        {
            OutError = TEXT("unknown field");
            return false;
        }
    }
    OutCommand = Obj;
    return true;
}
