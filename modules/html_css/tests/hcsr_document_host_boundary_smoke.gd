extends SceneTree

# What the host boundary owes a view: a removed document clears it and lets it
# rest, an element can be focused from script, a mutation is drawn in the frame
# that made it also in low-processor mode, and so is a new backdrop filter.
var failed := false
const SIZE := Vector2i(200, 120)

func _initialize():
    run.call_deferred()
    create_timer(45).timeout.connect(func(): quit(2))

func check(ok: bool, label: String):
    if not ok:
        failed = true
        push_error("HOST_BOUNDARY " + label)

func settle(frames := 8):
    for i in frames:
        await process_frame
        await RenderingServer.frame_post_draw

func pixel(x: int, y: int) -> Color:
    return root.get_texture().get_image().get_pixel(x, y)

func scheduler(view: HTMLView) -> Dictionary:
    return view.get_frame_scheduler_diagnostics().get('frame_synchronization', {})

func run():
    var background := ColorRect.new()
    background.color = Color(.1, .8, .2)
    background.set_anchors_and_offsets_preset(Control.PRESET_FULL_RECT)
    root.add_child(background)
    var view := HTMLView.new()
    view.size = SIZE
    view.viewport_size_mode = HTMLView.VIEWPORT_SIZE_FIXED
    view.fixed_viewport_size = SIZE
    view.logical_size = SIZE
    view.backend_preference = HTMLView.BACKEND_GPU_AUTO
    view.backdrop_filter_enabled = true
    var document := HTMLDocument.new()
    document.background_color = Color.TRANSPARENT
    document.html = "<style>html,body{margin:0;background:transparent}#a{width:80px;height:50px;background:red}#f{position:absolute;left:0;top:60px;width:60px;height:20px;border:0;background:rgb(0,0,255)}#f:focus{background:rgb(255,255,0);outline:0}</style><div id='a'></div><input id='f'><p id='plain'>x</p>"
    view.document = document
    root.add_child(view)
    await settle()
    check(pixel(20, 20).r > .9 and pixel(20, 20).g < .1, "the page is drawn")

    check(view.focus_element('f') == OK, "focus accepted")
    await settle()
    check(pixel(40, 70).r > .9 and pixel(40, 70).b < .1, "focused field restyled")
    check(view.focus_element('plain') == OK, "an element that takes no focus is no error")
    await settle()
    check(pixel(40, 70).r > .9, "focus stays")
    check(view.focus_element('missing') != OK, "a missing element is reported")
    check(view.blur_focused_element() == OK, "blur accepted")
    await settle()
    check(pixel(40, 70).b > .9 and pixel(40, 70).r < .1, "blurred field restyled")

    # Same-frame drawing in low-processor mode, from a callback late in the frame.
    OS.low_processor_usage_mode = true
    for i in 20:
        await process_frame
    await process_frame
    view.apply_element_mutations([{'operation': 'set_attribute', 'id': 'a', 'name': 'style', 'value': 'background:blue'}])
    var drawn := Engine.get_frames_drawn()
    await process_frame
    check(Engine.get_frames_drawn() == drawn + 1, "a mutation draws its own frame")
    check(pixel(20, 20).b > .9 and pixel(20, 20).r < .1, "and shows it")
    OS.low_processor_usage_mode = false

    # A backdrop filter appearing now is composed over this frame's scene.
    if RenderingServer.get_rendering_device() != null:
        await settle()
        view.apply_element_mutations([{'operation': 'set_attribute', 'id': 'a', 'name': 'style', 'value': 'background:transparent;backdrop-filter:invert(1)'}])
        await RenderingServer.frame_post_draw
        var first := pixel(20, 20)
        await settle()
        var later := pixel(20, 20)
        check(later.r > .7 and later.g < .4, "backdrop filter inverts the scene " + str(later))
        check(absf(first.r - later.r) < .03 and absf(first.g - later.g) < .03, "in its first frame " + str(first))

    view.document = null
    await settle()
    check(pixel(20, 20).g > .7 and pixel(20, 20).r < .2, "a removed document leaves nothing behind")
    var before: int = scheduler(view).get('preparations', 0)
    await settle()
    check(scheduler(view).get('preparations', 0) == before, "nothing is prepared without a document")
    view.document = document
    await settle()
    check(pixel(20, 20).r > .9 and pixel(20, 20).g < .1, "the document returns")
    print("HOST_BOUNDARY_OK" if not failed else "HOST_BOUNDARY_FAILED")
    quit(1 if failed else 0)
