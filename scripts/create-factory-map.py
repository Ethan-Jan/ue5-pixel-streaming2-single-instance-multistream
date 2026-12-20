"""Create /Game/Maps/Factory with a placed AFactorySceneActor and lighting.

Run with:
  UnrealEditor-Cmd.exe <project>.uproject -run=pythonscript -script=scripts/create-factory-map.py
"""

import unreal

MAP_PACKAGE = "/Game/Maps/Factory"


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

    scene_class = unreal.load_class(None, "/Script/FactoryCloud.FactorySceneActor")
    if scene_class is None:
        raise RuntimeError("FactorySceneActor class not available; build the C++ module first")
    light_class = unreal.DirectionalLight

    for actor in list(actor_subsystem.get_all_level_actors()):
        if actor.get_class() == scene_class or actor.get_class() == light_class:
            actor_subsystem.destroy_actor(actor)

    actor_subsystem.spawn_actor_from_class(scene_class, unreal.Vector(0, 0, 0))

    key = actor_subsystem.spawn_actor_from_class(
        light_class, unreal.Vector(0, 0, 0), unreal.Rotator(-50, 30, 0)
    )
    key.light_component.set_editor_property("intensity", 4.0)
    key.light_component.set_editor_property("cast_shadows", True)

    fill = actor_subsystem.spawn_actor_from_class(
        light_class, unreal.Vector(0, 0, 0), unreal.Rotator(-30, 210, 0)
    )
    fill.light_component.set_editor_property("intensity", 1.5)
    fill.light_component.set_editor_property("cast_shadows", False)

    unreal.EditorLevelLibrary.save_current_level()
    print(f"FactoryCloud preview level ready: {MAP_PACKAGE}")


if __name__ == "__main__":
    main()
