param(
    [string]$BaeExe = "d:\BAE-0.2.6-x86_64-windows\bae.exe",
    [string]$ProjectPath = "d:\IT\lele\assets\animations\lele_motion.bae",
    [string]$PreviewDir = "C:\Users\你干嘛\.gemini\antigravity\brain\46ef17ac-b8b5-4217-8c72-aa70e583988c\scratch\bae_preview"
)

$ErrorActionPreference = "Stop"

New-Item -ItemType Directory -Force -Path (Split-Path $ProjectPath -Parent) | Out-Null
New-Item -ItemType Directory -Force -Path $PreviewDir | Out-Null
if (Test-Path $ProjectPath) {
    Remove-Item -Force $ProjectPath
}

$aeScript = @'
// Build three cohesive motion comps for Lele Pulse inside BAE 0.2.6
var F = 1.0 / 30.0;

function addEllipseGroup(shapeLayer, name, cx, cy, rx, ry, strokeColor, strokeWidth, fillColor) {
    var root = shapeLayer.property("ADBE Root Vectors Group");
    var grp = root.addProperty("ADBE Vector Group");
    grp.name = name;
    var contents = grp.property("ADBE Vectors Group");
    var ell = contents.addProperty("ADBE Vector Shape - Ellipse");
    ell.property("ADBE Vector Ellipse Size").setValue([rx * 2, ry * 2]);
    ell.property("ADBE Vector Ellipse Position").setValue([cx, cy]);
    if (fillColor) {
        var fill = contents.addProperty("ADBE Vector Graphic - Fill");
        fill.property("ADBE Vector Fill Color").setValue(fillColor);
    }
    if (strokeColor && strokeWidth > 0) {
        var stroke = contents.addProperty("ADBE Vector Graphic - Stroke");
        stroke.property("ADBE Vector Stroke Color").setValue(strokeColor);
        stroke.property("ADBE Vector Stroke Width").setValue(strokeWidth);
        stroke.property("ADBE Vector Stroke Line Cap").setValue(2); // Round Cap
    }
    return grp;
}

function addArcPathGroup(shapeLayer, name, vertices, inTangents, outTangents, closed, strokeColor, strokeWidth) {
    var root = shapeLayer.property("ADBE Root Vectors Group");
    var grp = root.addProperty("ADBE Vector Group");
    grp.name = name;
    var contents = grp.property("ADBE Vectors Group");
    var pathProp = contents.addProperty("ADBE Vector Shape - Group").property("ADBE Vector Shape");
    var s = new Shape();
    s.vertices = vertices;
    s.inTangents = inTangents;
    s.outTangents = outTangents;
    s.closed = closed;
    pathProp.setValue(s);

    var stroke = contents.addProperty("ADBE Vector Graphic - Stroke");
    stroke.property("ADBE Vector Stroke Color").setValue(strokeColor);
    stroke.property("ADBE Vector Stroke Width").setValue(strokeWidth);
    stroke.property("ADBE Vector Stroke Line Cap").setValue(2);
    stroke.property("ADBE Vector Stroke Line Join").setValue(2);
    return grp;
}

function addTrim(group, startKeys, endKeys) {
    var contents = group.property("ADBE Vectors Group");
    var trim = contents.addProperty("ADBE Vector Filter - Trim");
    if (startKeys) {
        var sp = trim.property("ADBE Vector Trim Start");
        for (var i = 0; i < startKeys.length; i++) {
            sp.setValueAtTime(startKeys[i][0] * F, startKeys[i][1]);
        }
    }
    if (endKeys) {
        var ep = trim.property("ADBE Vector Trim End");
        for (var j = 0; j < endKeys.length; j++) {
            ep.setValueAtTime(endKeys[j][0] * F, endKeys[j][1]);
        }
    }
    return trim;
}

function addGlow(layer, threshold, radius, intensity) {
    try {
        var fx = layer.property("ADBE Effect Parade").addProperty("ADBE Glo2");
        if (fx) {
            fx.property(1).setValue(2); // Color based
            fx.property(2).setValue(threshold);
            fx.property(3).setValue(radius);
            fx.property(4).setValue(intensity);
        }
    } catch (e) {}
}

function addEaseOut(prop, tSec, easeInInfl) {
    try {
        var k = prop.nearestKeyIndex(tSec);
        if (k > 0) {
            var ei = new KeyframeEase(0, easeInInfl || 78);
            var eo = new KeyframeEase(0, 22);
            var dims = (prop.propertyValueType === PropertyValueType.TwoD_SPATIAL || prop.propertyValueType === PropertyValueType.TwoD) ? 2 : 1;
            var arrIn = [], arrOut = [];
            for (var i = 0; i < dims; i++) { arrIn.push(ei); arrOut.push(eo); }
            prop.setTemporalEaseAtKey(k, arrIn, arrOut);
        }
    } catch (e) {}
}

function addEasyEaseAll(prop, infl) {
    try {
        var n = prop.numKeys;
        var val = infl || 70;
        for (var k = 1; k <= n; k++) {
            var e = new KeyframeEase(0, val);
            var vt = prop.propertyValueType;
            var dims = (vt === PropertyValueType.TwoD_SPATIAL || vt === PropertyValueType.TwoD) ? 2 : (vt === PropertyValueType.ThreeD_SPATIAL || vt === PropertyValueType.ThreeD ? 3 : 1);
            var a = [];
            for (var i = 0; i < dims; i++) { a.push(e); }
            prop.setTemporalEaseAtKey(k, a, a);
        }
    } catch (e) {}
}

// ------------------------------------------------------------------
// 1. comp_splash_intro (960 x 540, 30 fps, 90 frames = 3.0s)
// ------------------------------------------------------------------
var cSplash = app.project.items.addComp("comp_splash_intro", 960, 540, 1.0, 3.0, 30);
cSplash.bgColor = [9/255, 9/255, 11/255];

var bgSolid = cSplash.layers.addSolid([9/255, 9/255, 11/255], "bg_stage", 960, 540, 1.0, 3.0);
bgSolid.property("ADBE Transform Group").property("ADBE Position").setValue([480, 270]);

// Outer converging dual white lines + delicate companion rails
var lineLayer = cSplash.layers.addShape();
lineLayer.name = "intro_lines";
var gLeftLine = addArcPathGroup(lineLayer, "line_left", [[-480, 0], [0, 0]], [[0,0],[0,0]], [[0,0],[0,0]], false, [1, 1, 1], 4.0);
addTrim(gLeftLine, [[30, 0], [42, 86]], [[0, 0], [32, 100]]);
var gRightLine = addArcPathGroup(lineLayer, "line_right", [[480, 0], [0, 0]], [[0,0],[0,0]], [[0,0],[0,0]], false, [1, 1, 1], 4.0);
addTrim(gRightLine, [[30, 0], [42, 86]], [[0, 0], [32, 100]]);
// Delicate parallel upper/lower echo lines
var gEchoL = addArcPathGroup(lineLayer, "echo_left", [[-480, -16], [-120, -16]], [[0,0],[0,0]], [[0,0],[0,0]], false, [0.85, 0.90, 0.96], 1.3);
addTrim(gEchoL, [[24, 0], [36, 100]], [[4, 0], [28, 100]]);
var gEchoR = addArcPathGroup(lineLayer, "echo_right", [[480, 16], [120, 16]], [[0,0],[0,0]], [[0,0],[0,0]], false, [0.85, 0.90, 0.96], 1.3);
addTrim(gEchoR, [[24, 0], [36, 100]], [[4, 0], [28, 100]]);
addGlow(lineLayer, 45, 22, 1.35);
var lineOp = lineLayer.property("ADBE Transform Group").property("ADBE Opacity");
lineOp.setValueAtTime(0 * F, 100);
lineOp.setValueAtTime(34 * F, 100);
lineOp.setValueAtTime(45 * F, 0);

// Center convergence acoustic pulse rings
var ringLayer = cSplash.layers.addShape();
ringLayer.name = "pulse_rings";
addEllipseGroup(ringLayer, "ring_inner", 0, 0, 74, 74, [1, 1, 1], 2.4, null);
var ringSc = ringLayer.property("ADBE Transform Group").property("ADBE Scale");
ringSc.setValueAtTime(30 * F, [8, 8]);
ringSc.setValueAtTime(52 * F, [185, 185]);
addEasyEaseAll(ringSc, 80);
var ringOp = ringLayer.property("ADBE Transform Group").property("ADBE Opacity");
ringOp.setValueAtTime(29 * F, 0);
ringOp.setValueAtTime(33 * F, 92);
ringOp.setValueAtTime(52 * F, 0);
addGlow(ringLayer, 50, 26, 1.4);

var ring2Layer = cSplash.layers.addShape();
ring2Layer.name = "pulse_ring_outer";
addEllipseGroup(ring2Layer, "ring_outer", 0, 0, 108, 108, [0.92, 0.95, 1.0], 1.6, null);
var ring2Sc = ring2Layer.property("ADBE Transform Group").property("ADBE Scale");
ring2Sc.setValueAtTime(34 * F, [12, 12]);
ring2Sc.setValueAtTime(64 * F, [215, 215]);
addEasyEaseAll(ring2Sc, 78);
var ring2Op = ring2Layer.property("ADBE Transform Group").property("ADBE Opacity");
ring2Op.setValueAtTime(33 * F, 0);
ring2Op.setValueAtTime(38 * F, 68);
ring2Op.setValueAtTime(64 * F, 0);

// Subtle 4-point star sparkles around merge impact
var sparkIntro = cSplash.layers.addShape();
sparkIntro.name = "impact_sparks";
var starPts = [[-1, -1], [1, 1]];
var offsets = [[-128, -74], [134, -68], [-116, 78], [126, 82]];
for (var s = 0; s < offsets.length; s++) {
    var ox = offsets[s][0], oy = offsets[s][1];
    addArcPathGroup(sparkIntro, "sp_v_" + s, [[ox, oy - 9], [ox, oy + 9]], [[0,0],[0,0]], [[0,0],[0,0]], false, [1, 1, 1], 2.0);
    addArcPathGroup(sparkIntro, "sp_h_" + s, [[ox - 9, oy], [ox + 9, oy]], [[0,0],[0,0]], [[0,0],[0,0]], false, [1, 1, 1], 2.0);
}
var spSc = sparkIntro.property("ADBE Transform Group").property("ADBE Scale");
spSc.setValueAtTime(34 * F, [40, 40]);
spSc.setValueAtTime(48 * F, [108, 108]);
spSc.setValueAtTime(66 * F, [125, 125]);
addEasyEaseAll(spSc, 75);
var spOp = sparkIntro.property("ADBE Transform Group").property("ADBE Opacity");
spOp.setValueAtTime(33 * F, 0);
spOp.setValueAtTime(40 * F, 95);
spOp.setValueAtTime(66 * F, 0);
addGlow(sparkIntro, 40, 16, 1.2);

// Smiling white line-art logo mark (fused seamlessly from center lines)
var smileLayer = cSplash.layers.addShape();
smileLayer.name = "smile_mark";
smileLayer.property("ADBE Transform Group").property("ADBE Position").setValue([480, 248]);
var gContour = addEllipseGroup(smileLayer, "face_contour", 0, 0, 86, 86, [1, 1, 1], 4.2, null);
addTrim(gContour, null, [[34, 0], [56, 100]]);
// Outer delicate halo ring around face contour
var gHalo = addEllipseGroup(smileLayer, "face_halo", 0, 0, 100, 100, [0.95, 0.97, 1.0], 1.2, null);
addTrim(gHalo, null, [[40, 0], [64, 100]]);

// Curved smiling eyes (left & right arcs)
var gEyeL = addArcPathGroup(smileLayer, "eye_left", [[-42, -16], [-18, -16]], [[0,0],[0,-16]], [[0,-16],[0,0]], false, [1, 1, 1], 4.4);
addTrim(gEyeL, null, [[40, 0], [54, 100]]);
var gEyeR = addArcPathGroup(smileLayer, "eye_right", [[18, -16], [42, -16]], [[0,0],[0,-16]], [[0,-16],[0,0]], false, [1, 1, 1], 4.4);
addTrim(gEyeR, null, [[42, 0], [56, 100]]);

// Smiling mouth fused from soundwave horizontal wings
var gMouth = addArcPathGroup(
    smileLayer,
    "mouth_smile",
    [[-64, 10], [-44, 10], [0, 44], [44, 10], [64, 10]],
    [[0,0],[0,0],[-26,0],[-12,18],[0,0]],
    [[0,0],[12,18],[26,0],[0,0],[0,0]],
    false,
    [1, 1, 1],
    4.6
);
addTrim(gMouth, null, [[33, 0], [54, 100]]);
addGlow(smileLayer, 48, 22, 1.25);

var smSc = smileLayer.property("ADBE Transform Group").property("ADBE Scale");
smSc.setValueAtTime(34 * F, [86, 86]);
smSc.setValueAtTime(52 * F, [104, 104]);
smSc.setValueAtTime(62 * F, [100, 100]);
smSc.setValueAtTime(78 * F, [100, 100]);
smSc.setValueAtTime(90 * F, [109, 109]);
addEasyEaseAll(smSc, 72);

var smOp = smileLayer.property("ADBE Transform Group").property("ADBE Opacity");
smOp.setValueAtTime(33 * F, 0);
smOp.setValueAtTime(40 * F, 100);
smOp.setValueAtTime(76 * F, 100);
smOp.setValueAtTime(89 * F, 0);

// Wordmark title
var tTitle = cSplash.layers.addText("LELE PULSE");
tTitle.name = "title_brand";
var td = tTitle.property("ADBE Text Properties").property("ADBE Text Document");
var doc = td.value;
doc.fontSize = 30;
doc.fillColor = [1, 1, 1];
doc.tracking = 220;
doc.justification = ParagraphJustification.CENTER_JUSTIFY;
doc.text = "LELE PULSE";
td.setValue(doc);
var tPos = tTitle.property("ADBE Transform Group").property("ADBE Position");
tPos.setValueAtTime(46 * F, [480, 398]);
tPos.setValueAtTime(62 * F, [480, 382]);
addEasyEaseAll(tPos, 80);
var tOp = tTitle.property("ADBE Transform Group").property("ADBE Opacity");
tOp.setValueAtTime(45 * F, 0);
tOp.setValueAtTime(60 * F, 100);
tOp.setValueAtTime(76 * F, 100);
tOp.setValueAtTime(89 * F, 0);

// Subtitle
var tSub = cSplash.layers.addText("LELE AUDIO STUDIO");
tSub.name = "title_sub";
var sdp = tSub.property("ADBE Text Properties").property("ADBE Text Document");
var sdoc = sdp.value;
sdoc.fontSize = 13;
sdoc.fillColor = [0.76, 0.78, 0.82];
sdoc.tracking = 240;
sdoc.justification = ParagraphJustification.CENTER_JUSTIFY;
sdoc.text = "LOCAL AUDIO STUDIO";
sdp.setValue(sdoc);
tSub.property("ADBE Transform Group").property("ADBE Position").setValue([480, 418]);
var subOp = tSub.property("ADBE Transform Group").property("ADBE Opacity");
subOp.setValueAtTime(52 * F, 0);
subOp.setValueAtTime(66 * F, 88);
subOp.setValueAtTime(76 * F, 88);
subOp.setValueAtTime(89 * F, 0);

// ------------------------------------------------------------------
// 2. comp_stage_pulse (320 x 320, 30 fps, 48 frames = 1.6s, transparent)
// ------------------------------------------------------------------
var cPulse = app.project.items.addComp("comp_stage_pulse", 320, 320, 1.0, 1.6, 30);
cPulse.bgColor = [0, 0, 0];

var pRing1 = cPulse.layers.addShape();
pRing1.name = "orbit_ring_a";
pRing1.property("ADBE Transform Group").property("ADBE Position").setValue([160, 160]);
var prA = addEllipseGroup(pRing1, "arc_a", 0, 0, 126, 126, [1, 1, 1], 4.0, null);
addTrim(prA, null, [[0, 62], [48, 62]]);
var prRot = pRing1.property("ADBE Transform Group").property("ADBE Rotate Z");
prRot.setValueAtTime(0 * F, 0);
prRot.setValueAtTime(48 * F, 360);
addGlow(pRing1, 30, 14, 0.9);
pRing1.property("ADBE Transform Group").property("ADBE Opacity").setValue(78);

var pRing2 = cPulse.layers.addShape();
pRing2.name = "orbit_ring_b";
pRing2.property("ADBE Transform Group").property("ADBE Position").setValue([160, 160]);
var prB = addEllipseGroup(pRing2, "arc_b", 0, 0, 142, 142, [1, 1, 1], 2.5, null);
addTrim(prB, [[0, 15], [48, 15]], [[0, 52], [48, 52]]);
var pr2Rot = pRing2.property("ADBE Transform Group").property("ADBE Rotate Z");
pr2Rot.setValueAtTime(0 * F, 180);
pr2Rot.setValueAtTime(48 * F, -180);
pRing2.property("ADBE Transform Group").property("ADBE Opacity").setValue(52);

var pWave = cPulse.layers.addShape();
pWave.name = "wave_expand";
pWave.property("ADBE Transform Group").property("ADBE Position").setValue([160, 160]);
addEllipseGroup(pWave, "wave_circle", 0, 0, 108, 108, [1, 1, 1], 3.2, null);
var pwSc = pWave.property("ADBE Transform Group").property("ADBE Scale");
pwSc.setValueAtTime(0 * F, [92, 92]);
pwSc.setValueAtTime(48 * F, [145, 145]);
var pwOp = pWave.property("ADBE Transform Group").property("ADBE Opacity");
pwOp.setValueAtTime(0 * F, 0);
pwOp.setValueAtTime(10 * F, 64);
pwOp.setValueAtTime(48 * F, 0);

// ------------------------------------------------------------------
// 3. comp_spark_burst (192 x 192, 30 fps, 18 frames = 0.6s, transparent)
// ------------------------------------------------------------------
var cSpark = app.project.items.addComp("comp_spark_burst", 192, 192, 1.0, 0.6, 30);
cSpark.bgColor = [0, 0, 0];

var skRing = cSpark.layers.addShape();
skRing.name = "burst_ring";
skRing.property("ADBE Transform Group").property("ADBE Position").setValue([96, 96]);
addEllipseGroup(skRing, "ripple", 0, 0, 32, 32, [1, 1, 1], 4.0, null);
var skRSc = skRing.property("ADBE Transform Group").property("ADBE Scale");
skRSc.setValueAtTime(0 * F, [22, 22]);
skRSc.setValueAtTime(18 * F, [260, 260]);
addEasyEaseAll(skRSc, 82);
var skROp = skRing.property("ADBE Transform Group").property("ADBE Opacity");
skROp.setValueAtTime(0 * F, 92);
skROp.setValueAtTime(18 * F, 0);

var skRays = cSpark.layers.addShape();
skRays.name = "burst_rays";
skRays.property("ADBE Transform Group").property("ADBE Position").setValue([96, 96]);
for (var r = 0; r < 8; r++) {
    var ang = r * (Math.PI / 4.0);
    var x1 = Math.cos(ang) * 26;
    var y1 = Math.sin(ang) * 26;
    var x2 = Math.cos(ang) * 78;
    var y2 = Math.sin(ang) * 78;
    var gr = addArcPathGroup(skRays, "ray_" + r, [[x1, y1], [x2, y2]], [[0,0],[0,0]], [[0,0],[0,0]], false, [1, 1, 1], 5.0);
    addTrim(gr, [[4, 0], [18, 100]], [[0, 0], [10, 100]]);
}
var srOp = skRays.property("ADBE Transform Group").property("ADBE Opacity");
srOp.setValueAtTime(0 * F, 100);
srOp.setValueAtTime(18 * F, 0);

app.project.save();
"CREATED_OK:" + cSplash.numLayers + ":" + cPulse.numLayers + ":" + cSpark.numLayers;
'@

# Send UTF-8 safe JSON-RPC message
function Send-McpMessage($proc, $obj) {
    $json = $obj | ConvertTo-Json -Compress -Depth 12
    $bytes = [System.Text.Encoding]::UTF8.GetBytes($json + "`n")
    $proc.StandardInput.BaseStream.Write($bytes, 0, $bytes.Length)
    $proc.StandardInput.BaseStream.Flush()
}

function Read-McpResponse($proc, $targetId) {
    while ($true) {
        $line = $proc.StandardOutput.ReadLine()
        if ($null -eq $line) { throw "BAE MCP stream closed before id=$targetId" }
        $trim = $line.Trim()
        if (-not $trim.StartsWith("{")) { continue }
        $msg = $trim | ConvertFrom-Json
        if ($msg.id -eq $targetId) { return $msg }
    }
}

Write-Host "[1/3] Starting BAE MCP server and building lele_motion.bae ..." -ForegroundColor Cyan
$psi = New-Object System.Diagnostics.ProcessStartInfo
$psi.FileName = $BaeExe
$psi.Arguments = "mcp `"$ProjectPath`" --create --name antigravity --instructions zh"
$psi.UseShellExecute = $false
$psi.RedirectStandardInput = $true
$psi.RedirectStandardOutput = $true
$psi.RedirectStandardError = $true
$psi.StandardOutputEncoding = [System.Text.Encoding]::UTF8
$psi.StandardErrorEncoding = [System.Text.Encoding]::UTF8
$psi.CreateNoWindow = $true
$proc = [System.Diagnostics.Process]::Start($psi)

try {
    Send-McpMessage $proc @{
        jsonrpc = "2.0"
        id = 1
        method = "initialize"
        params = @{
            protocolVersion = "2024-11-05"
            capabilities = @{}
            clientInfo = @{ name = "antigravity"; version = "1.0" }
        }
    }
    $initResp = Read-McpResponse $proc 1
    Write-Host "Connected to BAE MCP: $($initResp.result.serverInfo.name) $($initResp.result.serverInfo.version)"

    Send-McpMessage $proc @{
        jsonrpc = "2.0"
        method = "notifications/initialized"
        params = @{}
    }

    Send-McpMessage $proc @{
        jsonrpc = "2.0"
        id = 2
        method = "tools/call"
        params = @{
            name = "stage_describe"
            arguments = @{}
        }
    }
    $descResp = Read-McpResponse $proc 2
    Write-Host "Initial stage: $($descResp.result.content[0].text)"

    Send-McpMessage $proc @{
        jsonrpc = "2.0"
        id = 3
        method = "tools/call"
        params = @{
            name = "script_run"
            arguments = @{
                name = "build_lele_motion.jsx"
                source = $aeScript
                time_limit = 60
            }
        }
    }
    $runResp = Read-McpResponse $proc 3
    Write-Host "script_run result: $($runResp.result.content[0].text)"

    # Save named checkpoint
    Send-McpMessage $proc @{
        jsonrpc = "2.0"
        id = 4
        method = "tools/call"
        params = @{
            name = "history_checkpoint"
            arguments = @{
                name = "v1_lele_motion_base"
                note = "Initial Lele Pulse splash intro, stage pulse ring, and spark burst compositions"
            }
        }
    }
    $cpResp = Read-McpResponse $proc 4
    Write-Host "Checkpoint: $($cpResp.result.content[0].text)"

    # Verify comps via stage_describe
    Send-McpMessage $proc @{
        jsonrpc = "2.0"
        id = 5
        method = "tools/call"
        params = @{
            name = "stage_describe"
            arguments = @{ detail = "summary" }
        }
    }
    $desc2 = Read-McpResponse $proc 5
    Write-Host "Final stage:`n$($desc2.result.content[0].text)"

    # Export contact sheets via MCP render_contact_sheet
    $sheets = @(
        @{ id = 6; comp = "/comps/comp_splash_intro"; out = "sheet_splash.png"; frames = @(0, 12, 24, 32, 38, 46, 56, 68, 78, 86, 89) },
        @{ id = 7; comp = "/comps/comp_stage_pulse"; out = "sheet_pulse.png"; frames = @(0, 8, 16, 24, 32, 40) },
        @{ id = 8; comp = "/comps/comp_spark_burst"; out = "sheet_spark.png"; frames = @(0, 3, 6, 9, 12, 16) }
    )
    foreach ($sh in $sheets) {
        Send-McpMessage $proc @{
            jsonrpc = "2.0"
            id = $sh.id
            method = "tools/call"
            params = @{
                name = "render_contact_sheet"
                arguments = @{
                    comp = $sh.comp
                    frames = $sh.frames
                    columns = 4
                    thumb_width = 320
                }
            }
        }
        $sr = Read-McpResponse $proc $sh.id
        $imgItem = $sr.result.content | Where-Object { $_.type -eq "image" } | Select-Object -First 1
        if ($imgItem -and $imgItem.data) {
            $dstFile = Join-Path $PreviewDir $sh.out
            [System.IO.File]::WriteAllBytes($dstFile, [Convert]::FromBase64String($imgItem.data))
            Write-Host "Saved contact sheet: $dstFile"
        } else {
            Write-Host "Contact sheet text for $($sh.comp): $($sr.result.content[0].text)"
        }
    }
}
finally {
    if (-not $proc.HasExited) {
        $proc.StandardInput.Close()
        $proc.WaitForExit(5000) | Out-Null
        if (-not $proc.HasExited) { $proc.Kill() }
    }
}

Write-Host "[2/3] Project saved to: $ProjectPath" -ForegroundColor Green
if (Test-Path $ProjectPath) {
    Write-Host ("Project size: " + (Get-Item $ProjectPath).Length + " bytes")
}
