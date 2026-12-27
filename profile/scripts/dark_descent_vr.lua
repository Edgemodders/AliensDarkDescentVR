-- Aliens: Dark Descent - VR view for mouse and keyboard (UEVR 1.05 or newer)
--
-- Display only. It never changes stats, orders, saves or game files. It:
--   1. draws a small glowing marker in the 3D world where the game says your mouse is pointing
--   2. draws the game's flat crosshair on the HUD in line with the marker, as seen from your eyes.
--      The mouse plugin works out where; this script only draws it.
--   3. sizes the UI panel to match the game's own camera, so UI and world line up
--
-- Settings you may want to change:
local SETTINGS = {
    show_marker      = true,   -- glowing marker at the mouse position
    marker_size      = 0.12,   -- 1.0 = one metre wide in the game world
    marker_height    = 8.0,    -- how far above the ground it floats, in centimetres
    hide_crosshair   = true,   -- keep the crosshair in line with the marker (false = leave it on the real mouse)
    colour_marker    = true,   -- marker turns green / red / blue like the game's crosshair changes shape
    fit_ui_to_camera = true,   -- false = use UI Size from the UEVR menu instead
    min_ui_height    = 0.8,    -- never make the UI panel shorter than this, in metres
    max_ui_height    = 6.0,
}

local TAG = "[DarkDescentVR] "
local api = uevr.api
local params = uevr.params

local function log(message)
    -- "%" is special to log_info, so double it
    local text = (TAG .. tostring(message)):gsub("%%", "%%%%")
    params.functions.log_info(text)
end

-- Log each distinct problem once, so the log stays readable.
local seen = {}
local function log_once(key, message)
    if not seen[key] then
        seen[key] = true
        log(message)
    end
end

-- Run fn; on error log it once and return nil.
local function try(label, fn, ...)
    local ok, result = pcall(fn, ...)
    if not ok then
        log_once("error:" .. label, "ERROR in " .. label .. ": " .. tostring(result))
        return nil
    end
    return result
end

local function default_object(class_name)
    local class = api:find_uobject(class_name)
    return class and class:get_class_default_object() or nil
end

---------------------------------------------------------------------------
-- Diagnostics: what the game's cursor functions look like (logged once)
---------------------------------------------------------------------------
local function describe_function(object, name)
    local fn = object:get_class():find_function(name)
    if fn == nil then
        return name .. " = not found"
    end
    local parts = {}
    local field = fn:get_child_properties()
    while field ~= nil and #parts < 16 do
        parts[#parts + 1] = field:get_class():get_fname():to_string() .. " " .. field:get_fname():to_string()
        field = field:get_next()
    end
    return name .. "(" .. table.concat(parts, ", ") .. ")"
end

local described = {}
local function describe_controller(pc)
    local class_name = pc:get_class():get_full_name()
    if described[class_name] then return end
    described[class_name] = true
    log("Player controller: " .. class_name)
    for _, name in ipairs({ "GetCursorLocation", "GetCursorLocationForAction",
                            "ASFGetHitResultUnderCursor", "ASFDeprojectMousePositionToWorld" }) do
        try("describe " .. name, function() log("  " .. describe_function(pc, name)) end)
    end
end

---------------------------------------------------------------------------
-- Where is the mouse pointing in the world?
---------------------------------------------------------------------------
local function usable(v)
    if v == nil then return nil end
    local x, y, z = v.X, v.Y, v.Z
    if type(x) ~= "number" or type(y) ~= "number" or type(z) ~= "number" then return nil end
    if x ~= x or y ~= y or z ~= z then return nil end                  -- NaN
    if math.abs(x) + math.abs(y) + math.abs(z) < 0.001 then return nil end -- "no hit"
    if math.abs(x) > 1e7 or math.abs(y) > 1e7 or math.abs(z) > 1e7 then return nil end
    return x, y, z
end

local hit_result_struct = nil
local function engine_hit_location(pc)
    if hit_result_struct == nil then
        hit_result_struct = api:find_uobject("ScriptStruct /Script/Engine.HitResult")
        if hit_result_struct == nil then return nil end
    end
    local hit = StructObject.new(hit_result_struct)
    -- 0 = the Visibility trace channel
    if pc:call("GetHitResultUnderCursorByChannel", 0, false, hit) then
        return hit.ImpactPoint
    end
    return nil
end

local LOCATORS = {
    { "GetCursorLocation",          function(pc) return pc:call("GetCursorLocation") end },
    { "GetCursorLocationForAction", function(pc) return pc:call("GetCursorLocationForAction") end },
    { "engine trace",               engine_hit_location },
}

local function cursor_location(pc)
    for _, locator in ipairs(LOCATORS) do
        local x, y, z = usable(try(locator[1], locator[2], pc))
        if x then
            log_once("locator:" .. locator[1], "Mouse position is coming from: " .. locator[1])
            return x, y, z
        end
    end
    return nil
end

-- The game reports the spot on the ground. If a crate or wall is in front of it, use that
-- instead, so the marker is not hidden behind the thing you are pointing at.
local function pointer_location(pc)
    local x, y, z = cursor_location(pc)
    if x == nil then return nil end
    local hx, hy, hz = usable(try("front trace", engine_hit_location, pc))
    local camera = pc.PlayerCameraManager
    if hx == nil or camera == nil then return x, y, z end
    local cx, cy, cz = usable(camera:call("GetCameraLocation"))
    if cx == nil then return x, y, z end
    local function apart(ax, ay, az, bx, by, bz)
        return math.sqrt((ax - bx) ^ 2 + (ay - by) ^ 2 + (az - bz) ^ 2)
    end
    -- 2.5 m covers crates and doors but not ceilings the game has hidden
    if apart(hx, hy, hz, x, y, z) < 250 and apart(hx, hy, hz, cx, cy, cz) < apart(x, y, z, cx, cy, cz) then
        return hx, hy, hz
    end
    return x, y, z
end

---------------------------------------------------------------------------
-- The marker
---------------------------------------------------------------------------
local MESH_PATHS = { "/Engine/BasicShapes/Sphere.Sphere" }
local MATERIAL_PATHS = {
    "/Game/Material/Library_Material/Emissive/M_Emmisive_Yellow.M_Emmisive_Yellow",
    "/Game/Material/Library_Material/Emissive/M_GreenScreen.M_GreenScreen",
    "/Game/Material/Library_Material/Emissive/M_Emissive.M_Emissive",
}

local function load_asset(kind, path)
    local loaded = api:find_uobject(kind .. " " .. path)
    if loaded ~= nil then return loaded end

    local helpers = default_object("Class /Script/AssetRegistry.AssetRegistryHelpers")
    local data_struct = api:find_uobject("ScriptStruct /Script/CoreUObject.AssetData")
    if helpers == nil or data_struct == nil then return nil end

    local package = path:match("^(.-)%.")
    local data = StructObject.new(data_struct)
    data.ObjectPath  = path
    data.PackageName = package
    data.PackagePath = package:match("^(.*)/")
    data.AssetName   = path:match("%.(.*)$")
    return helpers:call("GetAsset", data)
end

local function load_first(kind, paths)
    for _, path in ipairs(paths) do
        local asset = try("load " .. path, load_asset, kind, path)
        if asset ~= nil then
            log_once("asset:" .. path, "Loaded " .. path)
            return asset
        end
    end
    return nil
end

local marker = { has_target = false, suppressed = false, paint = nil, colour = nil, normal = nil, actor = nil, mesh = nil, world = nil, visible = false, retry_at = 0, failures = 0 }

local function forget_marker()
    marker.actor, marker.mesh, marker.world, marker.visible = nil, nil, nil, false
    marker.paint, marker.colour, marker.normal = nil, nil, nil
    marker.has_target, marker.suppressed = false, false
end

local function create_marker(world)
    local statics     = default_object("Class /Script/Engine.GameplayStatics")
    local actor_class = api:find_uobject("Class /Script/Engine.Actor")
    local mesh_class  = api:find_uobject("Class /Script/Engine.StaticMeshComponent")
    local transform_s = api:find_uobject("ScriptStruct /Script/CoreUObject.Transform")
    assert(statics and actor_class and mesh_class and transform_s, "engine classes not found")

    local mesh_asset = load_first("StaticMesh", MESH_PATHS)
    assert(mesh_asset, "marker mesh not found")

    local transform = StructObject.new(transform_s)
    transform.Rotation.W = 1.0
    transform.Scale3D = Vector3f.new(1.0, 1.0, 1.0)

    -- 1 = always spawn, even if something is in the way
    local actor = statics:call("BeginDeferredActorSpawnFromClass", world, actor_class, transform, 1, nil)
    assert(actor, "could not spawn the marker")
    statics:call("FinishSpawningActor", actor, transform)
    actor:call("SetActorEnableCollision", false)

    local mesh = actor:call("AddComponentByClass", mesh_class, false, transform, false)
    assert(mesh, "could not add the marker mesh")

    -- It must be invisible to the game: no collision, no overlaps, no shadow.
    mesh:call("SetCollisionEnabled", 0)
    mesh:call("SetGenerateOverlapEvents", false)
    mesh:call("SetCastShadow", false)
    mesh:call("SetStaticMesh", mesh_asset)
    local material = load_first("Material", MATERIAL_PATHS)
    if material ~= nil then
        mesh:call("SetMaterial", 0, material)
        if SETTINGS.colour_marker then
            try("marker colour", function()
                marker.paint = mesh:call("CreateAndSetMaterialInstanceDynamicFromMaterial", 0, material)
                marker.normal = { 1.0, 0.6, 0.0 } -- yellow; the material's own colour is red
                marker.colour = nil -- painted on the next update
            end)
        end
    end
    local s = SETTINGS.marker_size
    mesh:call("SetWorldScale3D", Vector3f.new(s, s, s))

    marker.actor, marker.mesh, marker.world = actor, mesh, world:get_address()
    marker.visible = true
    log("Marker created")
end

local function marker_alive(world)
    return marker.mesh ~= nil
        and marker.world == world:get_address()
        and UEVR_UObjectHook.exists(marker.actor)
        and UEVR_UObjectHook.exists(marker.mesh)
end

local function set_marker_visible(visible)
    if marker.visible ~= visible then
        marker.visible = visible
        marker.mesh:call("SetVisibility", visible, true)
    end
end

local function update_marker(pc, world, now)
    if not marker_alive(world) then
        forget_marker()
        if now < marker.retry_at or marker.failures >= 5 then return end
        -- Only build one when there is something to point at (not in the main menu).
        if cursor_location(pc) == nil then return end
        marker.retry_at = now + 3.0
        try("create marker", create_marker, world)
        if marker.mesh == nil then
            marker.failures = marker.failures + 1
            return
        end
        marker.failures = 0
    end

    local x, y, z = pointer_location(pc)
    marker.has_target = x ~= nil
    set_marker_visible(marker.has_target and not marker.suppressed)
    if x ~= nil then
        marker.mesh:call("K2_SetWorldLocation",
            Vector3f.new(x, y, z + SETTINGS.marker_height), false, {}, true)
    end
end

---------------------------------------------------------------------------
-- The crosshair on the HUD
---------------------------------------------------------------------------
local OFF_SCREEN = 100000

-- Told to us by the mouse plugin, as "mode" or "aim;x;y":
--   aim = pointing at the board: draw the crosshair x, y pixels from the mouse ("-" = below the HUD, not drawn)
--   hud = on a HUD button,  menu = a menu is open or no mission,  flat = no headset or flat screen
--   rotate / drag / down = turning the camera / dragging the map / adjusting the HUD
local pointer, look_x, look_y = "flat", nil, nil
local SHOWS_MARKER = { aim = true, flat = true, drag = true, down = true }
local HIDES_CROSSHAIR = { rotate = true, drag = true, down = true }

-- Every cursor the game has loaded, not just the current one: it swaps them when you open the map.
local cursors = { list = {}, refresh_at = 0 }

local function find_cursors(current, pc, now)
    if now < cursors.refresh_at then
        for _, c in ipairs(cursors.list) do
            if c.address == current:get_address() then return end
        end
    end
    cursors.refresh_at = now + 0.5
    local found, seen_address = {}, {}
    local function add(widget)
        if widget == nil then return end
        local address = widget:get_address()
        if seen_address[address] then return end
        seen_address[address] = true
        -- Unreal ignores the position of a cursor's outer frame, so move the part inside it.
        local part = widget.WS_Cursor
        if part == nil then
            local tree = widget.WidgetTree
            part = tree and tree.RootWidget
        end
        if part == nil then return end
        found[#found + 1] = { address = address, widget = widget, part = part } -- x, y unknown: always set once
        local name = widget:get_class():get_full_name()
        log_once("cursor widget:" .. name, "Cursor widget: " .. name)
    end
    add(current)
    for _, class in ipairs({ api:find_uobject("Class /Script/ASF.CursorKeyboardrWidget") or false,
                             pc.IngameCursorClass or false, pc.MenuCursorClass or false }) do
        if class then
            for _, widget in ipairs(try("list cursors", class.get_objects_matching, class, false) or {}) do add(widget) end
        end
    end
    cursors.list = found
    log_once("cursors:" .. #found, "Cursors loaded: " .. #found)
end

local function crosshair_scale(part)
    local slate = default_object("Class /Script/UMG.SlateBlueprintLibrary")
    local scale = slate and slate:call("TransformScalarLocalToAbsolute", part:call("GetCachedGeometry"), 1.0)
    if type(scale) ~= "number" or scale ~= scale or scale < 0.2 or scale > 5 then return 1.0 end
    log_once("scale", string.format("Crosshair scale: %.2f", scale))
    return scale
end

-- Draw every cursor this many pixels away from the mouse.
local function place_crosshair(x, y)
    for _, c in ipairs(cursors.list) do
        if (c.x ~= x or c.y ~= y) and UEVR_UObjectHook.exists(c.widget) and UEVR_UObjectHook.exists(c.part) then
            local scale = 1.0
            if x ~= 0 or y ~= 0 then scale = try("crosshair scale", crosshair_scale, c.part) or 1.0 end
            local offset = StructObject.new(api:find_uobject("ScriptStruct /Script/CoreUObject.Vector2D"))
            offset.X, offset.Y = x / scale, y / scale
            c.part:call("SetRenderTranslation", offset)
            c.x, c.y = x, y
        end
    end
end

local COLOURS = {
    { "Fail",     "red",   { 1.0, 0.03, 0.02 } },
    { "Interact", "green", { 0.05, 1.0, 0.1 } },
    { "Skill",    "blue",  { 0.05, 0.4, 1.0 } },
}

local function paint_marker(widget)
    if marker.paint == nil or marker.normal == nil then return end
    local switcher = widget.WS_Cursor
    local active = switcher and switcher:call("GetActiveWidget")
    if active == nil then return end
    local kind = active:get_class():get_full_name()
    log_once("cursor:" .. kind, "Cursor type: " .. kind)
    local name, rgb = "normal", marker.normal
    for _, entry in ipairs(COLOURS) do
        if kind:find(entry[1], 1, true) then name, rgb = entry[2], entry[3]; break end
    end
    if name == marker.colour then return end
    local c = StructObject.new(api:find_uobject("ScriptStruct /Script/CoreUObject.LinearColor"))
    c.R, c.G, c.B, c.A = rgb[1], rgb[2], rgb[3], 1.0
    marker.paint:call("SetVectorParameterValue", "Color", c)
    marker.colour = name
end

local function update_crosshair(pc, engine, now)
    local game = engine.GameInstance
    local widget = game and game:call("GetCursorKeyboardrWidget")
    if widget == nil then return end
    if SETTINGS.hide_crosshair then
        find_cursors(widget, pc, now)
        if HIDES_CROSSHAIR[pointer] or (pointer == "aim" and look_x == nil) then place_crosshair(OFF_SCREEN, 0)
        elseif pointer == "aim" then place_crosshair(look_x, look_y)
        else place_crosshair(0, 0) end
        marker.suppressed = not SHOWS_MARKER[pointer]
        if marker.mesh ~= nil then set_marker_visible(marker.has_target and not marker.suppressed) end
    end
    try("paint marker", paint_marker, widget)
end

---------------------------------------------------------------------------
-- Make the UI panel cover exactly what the game's flat camera would show
---------------------------------------------------------------------------
local ui = { height = nil, next_check = 0 }

local function fit_ui(pc, now)
    if now < ui.next_check then return end
    ui.next_check = now + 0.25

    local camera = pc.PlayerCameraManager
    if camera == nil then return end
    local fov = camera:call("GetFOVAngle")
    if type(fov) ~= "number" or fov < 5 or fov > 170 then return end

    local vr = params.vr
    local width, height = vr.get_ui_width(), vr.get_ui_height()
    if width == nil or height == nil or width <= 0 or height <= 0 then return end
    local distance = tonumber((vr:get_mod_value("UI_Distance")):match("[%d%.]+"))
    if distance == nil then return end

    -- The game's FOV is horizontal; UEVR's UI Size is the panel's height.
    local wanted = 2 * distance * math.tan(math.rad(fov) / 2) * height / width
    wanted = math.max(SETTINGS.min_ui_height, math.min(SETTINGS.max_ui_height, wanted))

    if ui.height == nil or math.abs(wanted - ui.height) > 0.01 then
        ui.height = wanted
        vr.set_mod_value("UI_Size", string.format("%.3f", wanted))
        log_once("ui:" .. string.format("%.1f", fov),
            string.format("Camera FOV %.1f, UI panel height set to %.2f m", fov, wanted))
    end
end

---------------------------------------------------------------------------
UEVR_UObjectHook.activate()

local clock = 0
uevr.sdk.callbacks.on_pre_engine_tick(function(engine, delta)
    clock = clock + delta

    local pc = api:get_player_controller(0)
    if pc == nil then return end
    try("describe controller", describe_controller, pc)

    if SETTINGS.fit_ui_to_camera then
        try("fit UI", fit_ui, pc, clock)
    end

    if SETTINGS.show_marker then
        local viewport = api:get_engine().GameViewport
        local world = viewport and viewport.World
        if world ~= nil then
            try("update marker", update_marker, pc, world, clock)
            try("update crosshair", update_crosshair, pc, api:get_engine(), clock)
        end
    end
end)

uevr.sdk.callbacks.on_lua_event(function(name, data)
    if name ~= "DarkDescentPointer" then return end
    local mode, x, y = data:match("^(%a+);([^;]+);([^;]+)$")
    mode = mode or data
    if mode ~= pointer then log_once("pointer " .. mode, "Pointer: " .. mode) end
    pointer, look_x, look_y = mode, tonumber(x), tonumber(y)
end)

uevr.sdk.callbacks.on_script_reset(function()
    try("restore crosshair", place_crosshair, 0, 0)
    cursors.list, cursors.refresh_at = {}, 0
    if marker.actor ~= nil and UEVR_UObjectHook.exists(marker.actor) then
        try("remove marker", function() marker.actor:call("K2_DestroyActor") end)
    end
    forget_marker()
end)

log("Script loaded")
