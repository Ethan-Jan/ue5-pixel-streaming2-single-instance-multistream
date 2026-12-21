"""生成 /Game/Maps/Factory 预览关卡：放置 AFactorySceneActor 与两盏方向光。

运行方式：
  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script=scripts/create-factory-map.py

注意：.umap 以长度前缀形式内嵌 /Script/FactoryCloud，
因此改 C++ 模块名后必须重跑本脚本重建地图。
"""

import unreal

MAP_PACKAGE = "/Game/Maps/Factory"
# 关卡资源路径，与 Config/DefaultEngine.ini 的默认地图一致。


# 加载或新建关卡，清空旧的场景/灯光后按固定参数重新放置并保存。
def main():
    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PACKAGE):
        level = unreal.EditorAssetLibrary.load_asset(MAP_PACKAGE)
    else:
        level = unreal.EditorLevelLibrary.new_level(MAP_PACKAGE)
    if level is None:
        raise RuntimeError(f"Failed to create or load level {MAP_PACKAGE}")

    unreal.EditorLevelLibrary.load_level(MAP_PACKAGE)
    world = unreal.EditorLevelLibrary.get_editor_world()
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    # 加载 C++ 模块中的场景类；编译未完成时直接报错退出。
    scene_class = unreal.load_class(None, "/Script/FactoryCloud.FactorySceneActor")
    if scene_class is None:
        raise RuntimeError("FactorySceneActor class not available; build the C++ module first")
    light_class = unreal.DirectionalLight

    for actor in list(actor_subsystem.get_all_level_actors()):
        if actor.get_class() == scene_class or actor.get_class() == light_class:
            actor_subsystem.destroy_actor(actor)

    # 场景 Actor 的 OnConstruction 会在编辑器视口里程序化生成厂区。
    actor_subsystem.spawn_actor_from_class(scene_class, unreal.Vector(0, 0, 0))

    # 主光：强度 4、投射阴影。
    key = actor_subsystem.spawn_actor_from_class(
        light_class, unreal.Vector(0, 0, 0), unreal.Rotator(-50, 30, 0)
    )
    key.light_component.set_editor_property("intensity", 4.0)
    key.light_component.set_editor_property("cast_shadows", True)

    # 补光：强度 1.5、不投射阴影。
    fill = actor_subsystem.spawn_actor_from_class(
        light_class, unreal.Vector(0, 0, 0), unreal.Rotator(-30, 210, 0)
    )
    fill.light_component.set_editor_property("intensity", 1.5)
    fill.light_component.set_editor_property("cast_shadows", False)

    unreal.EditorLevelLibrary.save_current_level()
    print(f"FactoryCloud preview level ready: {MAP_PACKAGE}")


if __name__ == "__main__":
    main()
