def get_opts(platform):
    from SCons.Variables import BoolVariable, EnumVariable

    return [
        EnumVariable(
            "module_html_css_renderer",
            "HTML/CSS renderer implementation compiled into the module. 'none' keeps only the raw CPU frame receiver.",
            "hcsr_newest",
            allowed_values=("none", "hcsr_newest", "hcsr_newest_dll"),
        ),
        BoolVariable(
            "module_html_css_hcsr_auto_build",
            "Build missing or stale HCSR bundles on Unix and Android.",
            True,
        ),
    ]


def can_build(env, platform):
    return True


def configure(env):
    pass


def get_doc_classes():
    return [
        "CSSFile",
        "HTMLDocument",
        "HTMLFile",
        "HTMLRenderTarget",
        "HTMLSurface3D",
        "HTMLTexture2D",
        "HTMLView",
    ]


def get_doc_path():
    return "doc_classes"
