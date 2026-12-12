// Creates the Unity demo's object events: three events per object, one per
// kind of motion, each a single ProcAudio Contact instrument with the object's
// own body baked in (shape, material, size):
//   event:/Objects/Impacts/<Name>   impacts  -> bus:/Contact/Impacts
//   event:/Objects/Rolling/<Name>   rolling  -> bus:/Contact/Rolling
//   event:/Objects/Sliding/<Name>   sliding  -> bus:/Contact/Sliding
// A sound designer sets the level of a whole kind of motion with that bus's
// fader (live, over Live Update), and of one object's motion with its event. What the object meets
// is NOT baked in: the game describes the other body through the shared
// parameter presets below, so any object can hit, roll or slide on any other
// object or surface without authoring the combinations.
//
// Parameters (presets in "ProcAudio Contact"), set by the Unity contact manager:
//   Motion            Impact | Roll | Slide   -> plug-in Motion (0 / 2 / 3) and Level
//   Speed             m/s: hit speed (Impact) or rolling / slip speed
//   Held              Free | Held             -> Obj Mount (a held ball slides)
//   Target Shape      Ball | Stick | Box | Panel | Ground        -> Target (1..5)
//   Target Material   metal | glass | wood | plastic | rubber | stone |
//                     cardboard | concrete | ceramic             -> Tgt Material
//   Target Finish     Bare | Polished | Tiled | Carpeted         -> Tgt Finish
//   Target Mount      Free | Held | Resting | Built-in           -> Tgt Mount
//   Target Size       m (0.005..20)                              -> Tgt Size
//   Target Thickness  m (0 = auto, ..0.3)                        -> Tgt Thickness
// Each event's plug-in Level is fixed by its motion (MOTIONS below): Impact
// 0 dB (plus the object's own impact level, if OBJECTS gives one), Roll +35,
// Slide +20. These are the model's calibration, not the mix: change the mix
// with the buses' faders, which start at 0 dB. Rolling and sliding
// are physically much quieter than impacts (a slide's rms sits 44-56 dB under
// a drop's peak at 1 m); Slide was +50, which put slides on concrete as loud as
// the drops (2026-11-21). +20 leaves them 25-35 dB under, as heard in a room.
// Timeline: the instrument fills 0..0.1 s (Async + Cut, 2.5 s AHDSR release).
// A rolling or sliding event has a sustain point at 0.05 s, so it plays until
// the game stops the instance; an impact plays and rings out on its own.
// The game still sets Motion on every instance (the Unity demo references the
// impact event and finds the other two by path); the plug-in's motion is fixed
// per event.
//
// Run headless with FMOD Studio closed:
//   fmodstudiocl -script procaudio_demo_events.js FMOD_Project_Test.fspro
// then build:  fmodstudiocl -build FMOD_Project_Test.fspro
// Re-running refills the events in the Objects folder (edits to their tracks and
// parameters are lost; their GUIDs, which Unity references, are kept);
// the presets and buses are reused, and the buses keep their faders and effects. Keep OBJECTS in step with the Unity scene builder
// (Assets/ProcAudio/Editor/DemoSceneBuilder.cs).

var BALL = 0, STICK = 1, BOX = 2;
var METAL = 0, GLASS = 1, WOOD = 2, PLASTIC = 3, RUBBER = 4, STONE = 5, CARDBOARD = 6;

var OBJECTS = [
    // name,             shape, material,  size (m), thickness (m, 0 auto), hit,
    //                   impact level (dB, optional, added to Impact's 0 dB)
    ["Steel Ball",        BALL,  METAL,     0.06,  0,    0.3],
    ["Glass Ball",        BALL,  GLASS,     0.05,  0,    0.3],
    ["Wooden Ball",       BALL,  WOOD,      0.10,  0,    0.3],
    ["Rubber Ball",       BALL,  RUBBER,    0.12,  0,    0.3],
    ["Stone Ball",        BALL,  STONE,     0.14,  0,    0.3],
    ["Plastic Ball",      BALL,  PLASTIC,   0.08,  0,    0.3],
    ["Tin Box",           BOX,   METAL,     0.15,  0,    0.3],
    ["Wooden Box",        BOX,   WOOD,      0.20,  0,    0.3],
    ["Plastic Crate",     BOX,   PLASTIC,   0.35,  0,    0.3],
    // cardboard: -3 dB on landings, by ear (2026-12-09). The edge landing and
    // trapped-air boom made them 11-13 dB louder than before.
    ["Cardboard Box S",   BOX,   CARDBOARD, 0.40,  0,    0.3, -3],
    ["Cardboard Box M",   BOX,   CARDBOARD, 0.50,  0,    0.3, -3],
    ["Cardboard Box L",   BOX,   CARDBOARD, 0.60,  0,    0.3, -3],
    ["Wooden Stick",      STICK, WOOD,      0.60,  0.03, 0.8],
];

var EVENT_FOLDER = "Objects";
var BUS_GROUP = "Contact";     // bus:/Contact, with one bus per motion below
// One event per object and motion. gameMotion: the plug-in's Motion (0 Impact,
// 2 Roll, 3 Slide); level: its Level (dB) for object o; folder: the event's
// subfolder of Objects. The impact events, which Unity references, lay in
// Objects itself until 2026-12-12: the script moves them (GUIDs kept).
var MOTIONS = [
    { name: "Impact", folder: "Impacts", bus: "Impacts", gameMotion: 0, sustain: false,
      level: function (o) { return o[6] || 0; } },
    { name: "Roll", folder: "Rolling", bus: "Rolling", gameMotion: 2, sustain: true,
      level: function (o) { return 35; } },
    { name: "Slide", folder: "Sliding", bus: "Sliding", gameMotion: 3, sustain: true,
      level: function (o) { return 20; } },
];
var PRESET_FOLDER = "ProcAudio Contact";
var BANK = "Impacts";
var SPATIAL_MIN = 1, SPATIAL_MAX = 20;   // m: inverse rolloff (see makeEvent)
var RING_MS = 2500;            // AHDSR release: an impact rings out at most this long
                               // after its region; a stopped roll / slide fades with it

var ENUM = studio.project.parameterType.UserEnumeration;
var USER = studio.project.parameterType.User;
var PRESETS = [
    { name: "Motion", type: ENUM, min: 0, max: 2, enumerationLabels: ["Impact", "Roll", "Slide"] },
    { name: "Speed", type: USER, min: 0, max: 20, initial: 0 },   // m/s (plug-in v2.7: to 20)
    { name: "Held", type: ENUM, min: 0, max: 1, enumerationLabels: ["Free", "Held"] },
    { name: "Target Shape", type: ENUM, min: 0, max: 4, enumerationLabels: ["Ball", "Stick", "Box", "Panel", "Ground"], initial: 4 },
    { name: "Target Material", type: ENUM, min: 0, max: 8,
      enumerationLabels: ["metal", "glass", "wood", "plastic", "rubber", "stone", "cardboard", "concrete", "ceramic"], initial: 7 },
    { name: "Target Finish", type: ENUM, min: 0, max: 3, enumerationLabels: ["Bare", "Polished", "Tiled", "Carpeted"] },
    { name: "Target Mount", type: ENUM, min: 0, max: 3, enumerationLabels: ["Free", "Held", "Resting", "Built-in"], initial: 3 },
    { name: "Target Size", type: USER, min: 0.005, max: 20, initial: 4 },
    { name: "Target Thickness", type: USER, min: 0, max: 0.3, initial: 0 },
    // A/B listening (plug-in v2.6): which roughness the target's slides read
    { name: "Surface Data", type: ENUM, min: 0, max: 2,
      enumerationLabels: ["Tuned", "Measured", "Measured matched"], initial: 0 },
];

// How Studio evaluates automation (measured with a traced plug-in):
//  - between two points it interpolates in the plug-in dial's POSITION space
//    (0..1), each point's value being given in real units. For a dial with a
//    breakpoint curve (Speed, Tgt Size, Tgt Thickness: evenly spaced positions
//    -> the g_*_vals tables in procaudio_fmod.cpp) a point at every breakpoint
//    with value = the breakpoint gives exactly value = parameter in between.
//  - a labeled (enumeration) parameter HOLDS the value of the point at or
//    below it: every label needs its own point.
function dialPoints(vals) {
    return vals.map(function (v) { return [v, v]; });
}
function labelPoints(n, f) {   // labels 0 .. n - 1 -> plug-in value f(label)
    var pts = [];
    for (var i = 0; i < n; ++i) pts.push([i, f(i)]);
    return pts;
}
function same(i) { return i; }
var SIZE_VALS = [0.005, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1, 2, 5, 10, 20];
var THICK_VALS = [0, 0.0005, 0.001, 0.002, 0.005, 0.01, 0.02, 0.05, 0.1, 0.3];
var SPEED_VALS = [0, 0.05, 0.1, 0.25, 0.5, 1, 2, 5, 10, 20];   // = g_speed_vals in procaudio_fmod.cpp

// plug-in parameter <- preset, as automation points (preset value, plug-in value).
// Studio applies automation to FLOAT plug-in parameters only: the dropdowns
// (Motion, Target, Tgt Material, ...) are driven through the plug-in's "Game"
// floats (v2.5), which override them (-1 = off, else the dropdown index).
var AUTOMATION = [
    ["Game Target", "Target Shape", labelPoints(5, function (i) { return i + 1; })],   // 0 = "Same as object"
    ["Game Tgt Mat", "Target Material", labelPoints(9, same)],
    ["Game Tgt Finish", "Target Finish", labelPoints(4, same)],
    ["Game Tgt Mount", "Target Mount", labelPoints(4, same)],
    ["Game Obj Mount", "Held", labelPoints(2, same)],
    ["Tgt Size", "Target Size", dialPoints(SIZE_VALS)],
    ["Tgt Thickness", "Target Thickness", dialPoints(THICK_VALS)],
    ["Speed", "Speed", dialPoints(SPEED_VALS)],
    ["Surface Data", "Surface Data", labelPoints(3, same)],
];

var LOG = [];
function log(m) { LOG.push(String(m)); }

// Instruments saved by an older plug-in (e.g. a hand-made test event) lack the
// v2.5 Game parameters, and a bank build then rejects them ("not compatible with
// their placed instances"). Add what is missing to every ProcAudio instrument,
// as the ProcAudio Studio menu script does when a project opens.
var GAME_PARAMS = [["Game Motion", 3], ["Game Target", 5], ["Game Tgt Mat", 8],
                   ["Game Tgt Finish", 4], ["Game Tgt Mount", 3], ["Game Obj Mount", 3],
                   ["Surface Data", 2, 0]];   // v2.6: [name, maximum, value (default -1)]
function upgradeInstruments() {
    var n = 0;
    studio.project.model.PluginSound.findInstances().forEach(function (snd) {
        if (!snd.plugin || snd.plugin.identifier !== "ProcAudio Contact") return;
        var have = pluginParams(snd), added = false;
        GAME_PARAMS.forEach(function (g) {
            if (have[g[0]] !== undefined) return;
            var p = studio.project.create("FloatPluginParameter");
            p.name = g[0];
            var lo = g.length > 2 ? g[2] : -1;
            p.value = lo;
            p.curve = "{(0.000000," + lo.toFixed(6) + ")(1.000000," + g[1].toFixed(6) + ")}";
            snd.plugin.relationships.pluginParameters.add(p);
            added = true;
        });
        if (added) ++n;
    });
    if (n) log("upgraded " + n + " older ProcAudio instrument(s) with the v2.5 Game parameters");
}

function childNamed(folder, name, entity) {
    var found = null;
    folder.items.forEach(function (it) { if (it.name === name && it.isOfType(entity)) found = it; });
    return found;
}

function ensureFolder(parent, name, entity) {
    var f = childNamed(parent, name, entity);
    if (f) return f;
    f = studio.project.create(entity);
    f.name = name;
    f.folder = parent;
    return f;
}

function ensurePresets() {
    var ws = studio.project.workspace;
    var folder = ensureFolder(ws.masterParameterPresetFolder, PRESET_FOLDER, "ParameterPresetFolder");
    var out = {};
    PRESETS.forEach(function (def) {
        var owner = childNamed(folder, def.name, "ParameterPreset");
        var gp;
        if (owner) {
            gp = owner.parameter;
        } else {
            var d = { name: def.name, type: def.type, min: def.min, max: def.max };
            if (def.enumerationLabels) d.enumerationLabels = def.enumerationLabels;
            gp = ws.addGameParameter(d);
            gp.presetOwner.folder = folder;
            log("preset created: " + def.name);
        }
        // an existing preset keeps its GUID; its range follows the definition.
        // A labeled parameter's maximum is EXCLUSIVE (the runtime reports and clamps
        // to maximum - 1): it must be the number of labels, def.max + 1. With def.max
        // the game's last label played the one before it (2026-12-09: Ground ->
        // Panel, Built-in -> Resting, Carpeted -> Tiled, Slide -> Roll at +35 dB).
        gp.minimum = def.min;
        gp.maximum = def.type === ENUM ? def.max + 1 : def.max;
        if (def.initial !== undefined) gp.initialValue = def.initial;
        out[def.name] = gp;
    });
    return out;
}

function pluginParams(sound) {
    var map = {};
    sound.plugin.pluginParameters.forEach(function (p) { map[p.name] = p; });
    return map;
}

// The group bus bus:/Contact and one bus per motion under it. Existing buses
// are reused as they are: their faders and effects are the designer's mix.
function ensureBuses() {
    var master = studio.project.workspace.mixer.masterBus;
    var group = studio.project.lookup("bus:/" + BUS_GROUP);
    if (!group) {
        group = studio.project.create("MixerGroup");
        group.name = BUS_GROUP;
        group.output = master;
        log("bus created: " + group.getPath());
    }
    var out = {};
    MOTIONS.forEach(function (m) {
        var b = studio.project.lookup("bus:/" + BUS_GROUP + "/" + m.bus);
        if (!b) {
            b = studio.project.create("MixerGroup");
            b.name = m.bus;
            b.output = group;
            log("bus created: " + b.getPath());
        }
        out[m.name] = b;
    });
    return out;
}

function makeEvent(obj, folder, bank, presets, motion, bus, legacyFolder) {
    var ws = studio.project.workspace;
    var name = obj[0];
    // An existing event is emptied and refilled, not replaced: its GUID is what
    // Unity's EventReferences store, so it must survive a re-run. One still in
    // its old folder is moved, which keeps its GUID too.
    var ev = childNamed(folder, name, "Event");
    if (!ev && legacyFolder) {
        ev = childNamed(legacyFolder, name, "Event");
        if (ev) { ev.folder = folder; log("moved to " + ev.getPath()); }
    }
    if (ev) {
        ev.groupTracks.forEach(function (t) { studio.project.deleteObject(t); });
        ev.parameters.forEach(function (p) { studio.project.deleteObject(p); });
        studio.project.model.SustainPoint.findInstances().forEach(function (sp) {
            if (sp.timeline && sp.timeline.id === ev.timeline.id) studio.project.deleteObject(sp);
        });
    } else {
        ev = ws.addEvent(name, true);             // with a spatializer on the master track
        ev.folder = folder;
    }
    if (ev.banks.indexOf(bank) < 0) ev.relationships.banks.add(bank);
    ev.mixerInput.output = bus;   // the motion's bus: the designer's fader for it
    // Distance: inverse (1/r, -6 dB per doubling) from 1 m, where the plug-in is
    // calibrated (Pa at 1 m), to 20 m. Studio's default, Linear Squared, barely
    // attenuates at room distances (-2 dB at 3 m) and then falls off fast toward
    // 20 m: a roll stayed loud as it rolled away, then dropped all at once.
    ev.masterTrack.mixerGroup.effectChain.effects.forEach(function (e) {
        if (!e.isOfType("SpatialiserEffect")) return;
        e.distanceRolloffType = studio.project.distanceRolloffType.Inverse;
        e.overrideRange = true;
        e.minimumDistance = SPATIAL_MIN;
        e.maximumDistance = SPATIAL_MAX;
    });
    Object.keys(presets).forEach(function (k) { ev.addGameParameter(presets[k]); });

    var track = ev.addGroupTrack("Contact");
    var snd = ws.createPlugin("ProcAudio Contact");
    track.relationships.modules.add(snd);
    ev.timeline.relationships.modules.add(snd);
    snd.start = 0;
    snd.length = 0.1;
    // A plug-in instrument stops when the cursor leaves its region, Async or
    // not. Impacts: the cursor runs on, and Async + Cut lets the hit ring out
    // through the AHDSR release (the plug-in ends it sooner once it is quiet).
    // Roll / Slide: a sustain point inside the region holds the cursor while
    // Motion is Roll or Slide, so the instrument keeps playing until the game
    // stops the instance (which then fades through the same release).
    snd.isAsync = true;
    snd.isCutoff = true;
    var adsr = snd.addModulator("ADSRModulator", "volume");
    adsr.initialValue = 0; adsr.peakValue = 0; adsr.sustainValue = 0;
    adsr.attackTime = 0; adsr.holdTime = 0; adsr.decayTime = 0;
    adsr.releaseTime = RING_MS;

    if (motion.sustain) {   // a roll / slide plays until the game stops it
        var markers = ev.markerTracks.length ? ev.markerTracks[0] : ev.addMarkerTrack();
        markers.addSustainPoint(0.05, "Hold while " + (motion.name === "Roll" ? "rolling" : "sliding"));
    }

    var p = pluginParams(snd);
    p["Obj Shape"].value = obj[1];
    p["Obj Material"].value = obj[2];
    p["Obj Size"].value = obj[3];
    p["Obj Thickness"].value = obj[4];
    p["Obj Hit Pos"].value = obj[5];
    p["Render"].value = 0;            // Both: the owner of a contact plays the pair
    p["Game Motion"].value = motion.gameMotion;   // this event's motion, fixed
    p["Level"].value = motion.level(obj);         // calibration (dB); mix on the bus
    if (p["Fit Length"]) p["Fit Length"].value = 0;

    AUTOMATION.forEach(function (a) {
        if (!p[a[0]]) throw new Error("plug-in parameter '" + a[0] + "' missing: FMOD Studio needs procaudio_fmod v2.6+");
        var curve = p[a[0]].addAutomator("value").addAutomationCurve(presets[a[1]]);
        var pts = typeof a[2] === "function" ? a[2](obj) : a[2];
        pts.forEach(function (pt) { curve.addAutomationPoint(pt[0], pt[1]); });
    });
    log("event: " + ev.getPath() + " -> " + bus.getPath());
    return ev;
}

try {
    var ws = studio.project.workspace;
    var bank = studio.project.lookup("bank:/" + BANK);
    if (!bank) throw new Error("bank:/" + BANK + " not found");
    upgradeInstruments();
    var presets = ensurePresets();
    var folder = ensureFolder(ws.masterEventFolder, EVENT_FOLDER, "EventFolder");
    var buses = ensureBuses();
    MOTIONS.forEach(function (m) {
        var f = ensureFolder(folder, m.folder, "EventFolder");
        OBJECTS.forEach(function (o) { makeEvent(o, f, bank, presets, m, buses[m.name], m.name === "Impact" ? folder : null); });
    });
    log("save: " + studio.project.save());
} catch (e) {
    log("ERROR: " + e);
}

var logFile = studio.system.getFile(__dirname + "/procaudio_demo_events.log");
logFile.open(studio.system.openMode.WriteOnly);
logFile.writeText(LOG.join("\n") + "\n");
logFile.close();
