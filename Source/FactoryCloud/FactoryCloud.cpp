// 模块入口：注册 FactoryCloud 主游戏模块，名称必须与 PS2MultiStream.uproject 的 Modules 段一致。
// 工程文件名与模块名相互独立，打包产物名由 Source/FactoryCloud.Target.cs 决定。
#include "Modules/ModuleManager.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, FactoryCloud, "FactoryCloud");
