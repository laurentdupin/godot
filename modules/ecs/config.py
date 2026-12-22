def can_build(env, platform):
    # The batch VM stores vectors as 32-bit values.
    env.module_add_dependencies("ecs", ["gdscript"], False)
    return env["precision"] != "double"


def configure(env):
    pass


def get_doc_classes():
    return [
        "ECSScriptBatch",
    ]


def get_doc_path():
    return "doc_classes"
