
#include "wifi_control.h"

#include <WiFi.h>
#include <WebServer.h>

#include "motor.h"
#include "lift_motor.h"
#include "motion.h"
#include "encoder.h"
#include "safety.h"
#include "mission.h"

// =====================================================
// Wi-Fi 配置
// =====================================================

static const char* WIFI_SSID = "WallRobot-V1";
static const char* WIFI_PASSWORD = "robot1234";

static WebServer server(80);

static bool wifiReady = false;
static bool controlArmed = false;
static uint32_t controlSession = 0;
// 浏览器控制动作序号：拒绝迟到的旧请求，防止旧方向/旧停止覆盖新方向。
static uint32_t latestControlRequestSequence = 0;
static bool haveControlRequestSequence = false;

// =====================================================
// 手机控制网页
// =====================================================

static const char WEB_PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="UTF-8">
<meta name="viewport"
content="width=device-width, initial-scale=1.0">
<title>爬壁机器人控制台</title>

<style>
body {
    font-family: Arial, sans-serif;
    background: #f1f3f5;
    margin: 0;
    padding: 18px;
    text-align: center;
}

h2 {
    margin-bottom: 8px;
}

.panel {
    background: white;
    border-radius: 14px;
    padding: 16px;
    margin: 12px auto;
    max-width: 420px;
}

.grid {
    display: grid;
    grid-template-columns: repeat(3, 1fr);
    gap: 10px;
}

button {
    min-height: 65px;
    border: none;
    border-radius: 12px;
    background: #2477d4;
    color: white;
    font-size: 18px;
    font-weight: bold;
    touch-action: none;
    user-select: none;
}

button:active {
    background: #15539b;
}

.stop {
    background: #d93636;
}

input {
    width: 90%;
}

.info {
    line-height: 1.8;
    text-align: left;
    font-size: 15px;
}
</style>
</head>

<body>

<h2>爬壁机器人 V1.0</h2>
<p>ESP32 Wi-Fi 控制台</p>

<div class="panel">
    <h3>运动控制</h3>

    <div class="grid">
        <div></div>
        <button data-cmd="forward">前进</button>
        <div></div>

        <button data-cmd="left">左转</button>
        <button class="stop" id="stopButton">停止</button>
        <button data-cmd="right">右转</button>

        <div></div>
        <button data-cmd="backward">后退</button>
        <div></div>
    </div>

    <p>按住方向按钮运动，松开立即停止。</p>
</div>

<div class="panel">
    <h3>轭片升降控制</h3>
    <div class="grid">
        <div></div>
        <button data-cmd="lift_up" style="background:#16845b;">轭片上升</button>
        <div></div>
        <div></div>
        <button data-cmd="lift_down" style="background:#b36b16;">轭片下降</button>
        <div></div>
    </div>
    <p>两台升降电机同步动作；按住运行，松开停止。</p>
</div>

<div class="panel">
    <h3>速度设置</h3>

    <input
        type="range"
        id="speed"
        min="0"
        max="255"
        value="120"
    >

    <p>当前 PWM：<span id="speedValue">120</span></p>
<p style="font-size:12px;color:#666;">速度设置在下一次按下方向键时生效；运动过程中不会实时改变当前速度。</p>
</div>

<div class="panel">
    <h3>运行状态</h3>

    <div class="info">
        热点状态：<span id="wifi">读取中</span><br>
        手机连接：<span id="clients">0</span> 台设备<br>
        控制会话：<span id="armed">未建立</span><br>
        任务状态：<span id="mission">读取中</span><br>
        安全状态：<span id="safety">读取中</span><br>
        左轮 PWM 指令：<span id="leftPwm">0</span><br>
        右轮 PWM 指令：<span id="rightPwm">0</span><br>
        左轮编码器：<span id="leftCount">0</span><br>
        右轮编码器：<span id="rightCount">0</span>
    </div>
    <button type="button" id="resetEncoderButton" style="margin-top:12px;background:#666;min-height:44px;font-size:15px;">清零编码器计数</button>
<p id="encoderResetResult" style="font-size:12px;color:#666;">仅在停止并解除控制会话后允许清零。</p>
    <p style="font-size:12px;color:#666;">PWM 是控制输出指令，不代表实际转速；编码器数值需完成硬件测试后确认。</p>
</div>

<script>
let heartbeatTimer = null;
let activeCommand = null;
let activeSession = null;
let requestedCommand = null;
let requestedSequence = 0;
let controlSequence = 0;
let controlSequenceReady = false;
let sequenceSyncPromise = null;
let controlStarting = false;
let statusRequestInFlight = false;
let stopRequestInFlight = false;
let activePointerId = null;

function nextControlSequence() {
    controlSequence = (controlSequence + 1) >>> 0;
    if (controlSequence === 0) controlSequence = 1;
    return controlSequence;
}

async function syncControlSequence() {
    if (controlSequenceReady) return;
    if (!sequenceSyncPromise) {
        sequenceSyncPromise = fetch("/api/control/sequence", { cache: "no-store" })
            .then(async response => {
                if (!response.ok) throw new Error("控制序号同步失败");
                const value = Number((await response.text()).trim());
                if (!Number.isFinite(value)) throw new Error("控制序号无效");
                controlSequence = value >>> 0;
                controlSequenceReady = true;
            })
            .catch(error => {
                sequenceSyncPromise = null;
                throw error;
            });
    }
    await sequenceSyncPromise;
}

// 页面加载后提前同步控制序号，避免第一次按键才发起同步请求。
const initialSequenceSync = syncControlSequence();
initialSequenceSync.catch(error => console.log("控制序号预同步失败", error));

async function postData(url, data = {}) {
    const body = new URLSearchParams(data);
    const response = await fetch(url, {
        cache: "no-store",
        method: "POST",
        headers: { "Content-Type": "application/x-www-form-urlencoded" },
        body: body.toString()
    });
    if (!response.ok) throw new Error("HTTP " + response.status);
    return response;
}

function clearHeartbeat() {
    if (heartbeatTimer !== null) {
        clearTimeout(heartbeatTimer);
        heartbeatTimer = null;
    }
}

// 每个控制动作携带序号；旧心跳即使迟到，也不能影响新控制动作。
async function heartbeatLoop(session, sequence) {
    if (activeSession !== session || requestedSequence !== sequence || requestedCommand === null) return;
    try {
        await postData("/api/heartbeat", { session: session, seq: sequence });
    } catch (error) {
        console.log("心跳失败，执行停车", error);
        if (activeSession === session && requestedSequence === sequence) stopMotion();
        return;
    }
    if (activeSession === session && requestedSequence === sequence && requestedCommand !== null) {
        heartbeatTimer = setTimeout(() => heartbeatLoop(session, sequence), 180);
    }
}

// 停车动作也使用更大的序号，迟到的旧运动请求不能覆盖停车。
async function stopMotion() {
    requestedCommand = null;
    activeCommand = null;
    activeSession = null;
    clearHeartbeat();
    stopRequestInFlight = true;
    try {
        await syncControlSequence();
        const sequence = nextControlSequence();
        requestedSequence = sequence;
        await postData("/api/stop", { seq: sequence });
    } catch (error) {
        console.log("停止请求失败；ESP32 通信超时保护仍会停车", error);
    } finally {
        stopRequestInFlight = false;
        // 停车请求完成后再读取状态，避免状态查询与停车请求争用。
        updateStatus();
    }
}

async function startMotion(command, sequence = null) {
    if (sequence === null) {
        if (!controlStarting && activeSession !== null && activeCommand === command) return;
        requestedCommand = command;
        try {
            await syncControlSequence();
        } catch (error) {
            console.log("无法同步控制序号", error);
            return;
        }
        // 等待同步期间若用户已经松开或改按其他方向，不执行旧动作。
        if (requestedCommand !== command) return;
        sequence = nextControlSequence();
        requestedSequence = sequence;
    }
    if (controlStarting) return;
    if (requestedSequence !== sequence || requestedCommand !== command) return;

    if (activeSession !== null) {
        activeSession = null;
        activeCommand = null;
        clearHeartbeat();
    }

    controlStarting = true;
    try {
        // 单次请求完成：建立会话、刷新安全心跳并执行最新动作。
        // 避免原先 arm -> heartbeat -> command 三次往返造成的启动延迟。
        const controlResponse = await postData("/api/control", {
            cmd: command,
            speed: document.getElementById("speed").value,
            seq: sequence
        });
        if (requestedSequence !== sequence || requestedCommand !== command) return;

        // 控制接口直接返回会话编号，不再额外请求一次。
        const session = (await controlResponse.text()).trim();
        if (requestedSequence !== sequence || requestedCommand !== command) return;
        if (!session) throw new Error("控制会话建立失败");
        activeSession = session;
        activeCommand = command;
        heartbeatLoop(session, sequence);
    } catch (error) {
        console.log("运动请求失败", error);
        if (requestedSequence === sequence && requestedCommand === command) {
            requestedCommand = null;
            activeCommand = null;
            activeSession = null;
            clearHeartbeat();
            // 失败时仅发送当前序号的停车，避免旧失败处理停止后来的新动作。
            try {
                await syncControlSequence();
                const stopSequence = nextControlSequence();
                requestedSequence = stopSequence;
                await postData("/api/stop", { seq: stopSequence });
            } catch (_) {}
        }
    } finally {
        controlStarting = false;
        if (requestedCommand !== null && activeCommand !== requestedCommand) {
            startMotion(requestedCommand, requestedSequence);
        }
    }
}

// 方向按钮：按下运动，松开停车；只响应当前按下的触点释放。
document.querySelectorAll("[data-cmd]").forEach(button => {
    button.addEventListener("pointerdown", event => {
        event.preventDefault();
        activePointerId = event.pointerId;
        if (button.setPointerCapture) button.setPointerCapture(event.pointerId);
        startMotion(button.dataset.cmd);
    });

    button.addEventListener("pointerup", event => {
        event.preventDefault();
        if (activePointerId === event.pointerId) {
            activePointerId = null;
            stopMotion();
        }
    });

    button.addEventListener("pointercancel", event => {
        if (activePointerId === event.pointerId) {
            activePointerId = null;
            stopMotion();
        }
    });
});

document.getElementById("stopButton").addEventListener("click", () => {
    activePointerId = null;
    stopMotion();
});
window.addEventListener("blur", () => {
    activePointerId = null;
    stopMotion();
});
document.addEventListener("visibilitychange", () => {
    if (document.hidden) {
        activePointerId = null;
        stopMotion();
    }
});

const speedSlider = document.getElementById("speed");
speedSlider.addEventListener("input", () => {
    document.getElementById("speedValue").textContent = speedSlider.value;
});

// 状态仅在完全空闲时读取。按住运动、建立控制会话、心跳维持或停车请求期间，
// 不发送状态 HTTP 请求，避免与实时控制/心跳争用 ESP32 的同步 WebServer。
async function updateStatus() {
    if (statusRequestInFlight || controlStarting || stopRequestInFlight ||
        requestedCommand !== null || activeSession !== null) return;
    statusRequestInFlight = true;
    try {
        const response = await fetch("/api/status", { cache: "no-store" });
        if (!response.ok) throw new Error("HTTP " + response.status);
        const data = await response.json();
        document.getElementById("wifi").textContent = data.wifi ? "热点运行中" : "热点异常";
        document.getElementById("safety").textContent = data.safe ? "心跳有效，可接收运动指令" : "安全锁定 / 等待心跳";
        document.getElementById("mission").textContent = data.mission;
        document.getElementById("resetEncoderButton").disabled = data.armed || data.leftPwm !== 0 || data.rightPwm !== 0;
        document.getElementById("armed").textContent = data.armed ? "有效" : "未建立 / 已失效";
        document.getElementById("leftPwm").textContent = data.leftPwm;
        document.getElementById("rightPwm").textContent = data.rightPwm;
        document.getElementById("leftCount").textContent = data.left;
        document.getElementById("rightCount").textContent = data.right;
        document.getElementById("clients").textContent = data.clients;
    } catch (error) {
        document.getElementById("wifi").textContent = "状态读取失败";
        document.getElementById("safety").textContent = "状态未知；请停止操作";
    } finally {
        statusRequestInFlight = false;
    }
}

document.getElementById("resetEncoderButton").addEventListener("click", async () => {
    try {
        await postData("/api/encoder/reset");
        await updateStatus();
    } catch (error) {
        console.log("编码器清零失败", error);
    }
});

// 空闲时每 2.5 秒刷新一次；运动期间由 updateStatus 的门控完全暂停。
setInterval(updateStatus, 2500);
updateStatus();
</script>

</body>
</html>
)rawliteral";

// 使当前控制会话失效，并立即执行软件停车
static void invalidateControlSession() {
    controlArmed = false;
    ++controlSession;
    if (controlSession == 0) controlSession = 1;
    safetyStop();
}

// 解析控制序号。序号采用 uint32_t，允许自然回绕。
static bool readControlSequence(uint32_t &sequence) {
    if (!server.hasArg("seq")) return false;
    String value = server.arg("seq");
    if (value.length() == 0) return false;
    for (size_t i = 0; i < value.length(); ++i) {
        if (value[i] < '0' || value[i] > '9') return false;
    }
    sequence = (uint32_t)strtoul(value.c_str(), nullptr, 10);
    return sequence != 0;
}

// 新的按键/停车动作必须使用比之前更新的序号。
static bool acceptNewControlSequence() {
    uint32_t sequence = 0;
    if (!readControlSequence(sequence)) return false;
    if (haveControlRequestSequence && (int32_t)(sequence - latestControlRequestSequence) <= 0) {
        return false;
    }
    latestControlRequestSequence = sequence;
    haveControlRequestSequence = true;
    return true;
}

// 心跳和运动指令只能属于当前最新动作。
static bool requestHasCurrentControlSequence() {
    uint32_t sequence = 0;
    return haveControlRequestSequence && readControlSequence(sequence) &&
           sequence == latestControlRequestSequence;
}

// =====================================================
// 发送 JSON 状态
// =====================================================

static void handleStatus() {

    int32_t leftCount = 0;
    int32_t rightCount = 0;

    encoderGetCounts(leftCount, rightCount);

    String json = "{";

    json += "\"wifi\":";
    json += (wifiReady && WiFi.getMode() == WIFI_AP) ? "true," : "false,";
    json += "\"safe\":";
    json += safetyIsSafe() ? "true," : "false,";
    json += "\"armed\":";
    json += controlArmed ? "true," : "false,";

    json += "\"mission\":\"";
    switch (missionGetState()) {
        case MissionState::BOOT: json += "BOOT"; break;
        case MissionState::SAFETY_LOCKED: json += "安全锁定"; break;
        case MissionState::READY: json += "READY / 待命"; break;
        case MissionState::MOVING: json += "运动指令输出中"; break;
        default: json += "UNKNOWN"; break;
    }
    json += "\",";

    json += "\"leftPwm\":";
    json += String(motorGetLeftSpeed());
    json += ",";
    json += "\"rightPwm\":";
    json += String(motorGetRightSpeed());
    json += ",";

    json += "\"left\":";
    json += String(leftCount);
    json += ",";

    json += "\"right\":";
    json += String(rightCount);
    json += ",";

    json += "\"clients\":";
    json += String(WiFi.softAPgetStationNum());

    json += "}";

    server.send(
        200,
        "application/json",
        json
    );
}

// 返回 ESP32 当前控制序号，网页刷新后可继续使用递增序号。
static void handleControlSequence() {
    server.send(200, "text/plain", String(latestControlRequestSequence));
}

// =====================================================
// 编码器计数清零接口
// =====================================================

static void handleEncoderReset() {
    // 只允许在安全锁定/停止状态下清零，避免运行中丢失累计位移
    if (controlArmed || motorGetLeftSpeed() != 0 || motorGetRightSpeed() != 0) {
        server.send(409, "text/plain", "Stop and disarm before resetting encoders");
        return;
    }

    encoderResetCounts();
    server.send(200, "text/plain", "ENCODERS RESET");
}

// =====================================================
// 新控制会话接口：只有用户重新按下方向键才可解除停止锁
// =====================================================

static void handleControl() {
    if (!acceptNewControlSequence()) {
        server.send(409, "text/plain", "Stale control action");
        return;
    }
    if (!server.hasArg("cmd")) {
        safetyStop();
        controlArmed = false;
        server.send(400, "text/plain", "Missing command");
        return;
    }
    String command = server.arg("cmd");
    if (command != "forward" && command != "backward" &&
        command != "left" && command != "right" &&
        command != "lift_up" && command != "lift_down") {
        safetyStop();
        controlArmed = false;
        server.send(400, "text/plain", "Unknown command");
        return;
    }
    int speed = motionGetSpeed();
    if (server.hasArg("speed")) {
        String value = server.arg("speed");
        if (value.length() == 0) {
            safetyStop(); controlArmed = false;
            server.send(400, "text/plain", "Invalid speed"); return;
        }
        for (size_t i = 0; i < value.length(); ++i) {
            if (value[i] < '0' || value[i] > '9') {
                safetyStop(); controlArmed = false;
                server.send(400, "text/plain", "Invalid speed"); return;
            }
        }
        speed = value.toInt();
    }
    if (speed < 0 || speed > 255) {
        safetyStop(); controlArmed = false;
        server.send(400, "text/plain", "Invalid speed"); return;
    }

    // 新动作原子切换：先停旧动作，再更新会话和心跳，最后执行新动作。
    safetyStop();
    ++controlSession;
    if (controlSession == 0) controlSession = 1;
    controlArmed = true;
    safetyHeartbeat();

    if (command == "lift_up") {
        liftMotorUp();
    } else if (command == "lift_down") {
        liftMotorDown();
    } else {
        liftMotorStop();
        motionSetSpeed(speed);
        motorSetStandby(true);
        if (command == "forward") motionForward();
        else if (command == "backward") motionBackward();
        else if (command == "left") motionTurnLeft();
        else if (command == "right") motionTurnRight();
    }
    server.send(200, "text/plain", String(controlSession));
}


static void handleArm() {
    if (!acceptNewControlSequence()) {
        server.send(409, "text/plain", "Stale control action");
        return;
    }

    // 新会话开始前先确保电机处于停止状态
    safetyStop();
    controlSession++;
    if (controlSession == 0) controlSession = 1;
    controlArmed = true;
    safetyHeartbeat();

    server.send(200, "text/plain", String(controlSession));
}

static bool requestHasCurrentSession() {
    if (!controlArmed || !server.hasArg("session")) return false;
    return server.arg("session") == String(controlSession);
}

// =====================================================
// 心跳接口
// =====================================================

static void handleHeartbeat() {

    // 迟到的旧心跳只拒绝，不得让它关闭当前的新控制会话。
    if (!requestHasCurrentControlSequence() || !requestHasCurrentSession()) {
        server.send(409, "text/plain", "Stale heartbeat");
        return;
    }
    if (safetyIsTimedOut()) {
        invalidateControlSession();
        server.send(409, "text/plain", "Control session expired; press a direction again");
        return;
    }

    safetyHeartbeat();

    server.send(
        200,
        "text/plain",
        "OK"
    );
}

// =====================================================
// 停止接口
// =====================================================

static void handleStop() {
    // 迟到的旧停止请求不能停掉用户后来发出的新方向。
    if (!acceptNewControlSequence()) {
        server.send(409, "text/plain", "Stale stop request");
        return;
    }

    invalidateControlSession();
    server.send(200, "text/plain", "STOPPED");
}

// =====================================================
// 运动指令接口
// =====================================================

static void handleCommand() {

    // 先检查动作序号；迟到的旧运动指令不能覆盖最新方向或停车。
    if (!requestHasCurrentControlSequence()) {
        server.send(409, "text/plain", "Stale command");
        return;
    }

    if (!server.hasArg("cmd")) {
        invalidateControlSession();
        server.send(400, "text/plain", "Missing command; control stopped");
        return;
    }

    // 旧控制会话的延迟请求不能在停止后重新启动电机
    if (!requestHasCurrentSession()) {
        server.send(409, "text/plain", "Control session expired");
        return;
    }

    // 没有有效心跳，不允许运动
    if (!safetyIsSafe()) {
        invalidateControlSession();
        server.send(403, "text/plain", "Safety locked; press a direction again");
        return;
    }

    String command = server.arg("cmd");

    // 先校验命令名称，任何无效请求都不能使能驱动器
    if (command != "forward" && command != "backward" &&
        command != "left" && command != "right" &&
        command != "lift_up" && command != "lift_down") {
        invalidateControlSession();
        server.send(400, "text/plain", "Unknown command; control stopped");
        return;
    }

    int speed = motionGetSpeed();
    if (server.hasArg("speed")) {
        String speedText = server.arg("speed");
        if (speedText.length() == 0) {
            invalidateControlSession();
            server.send(400, "text/plain", "Invalid speed; control stopped");
            return;
        }
        for (size_t i = 0; i < speedText.length(); ++i) {
            if (speedText[i] < '0' || speedText[i] > '9') {
                invalidateControlSession();
                server.send(400, "text/plain", "Invalid speed; control stopped");
                return;
            }
        }
        speed = speedText.toInt();
    }

    if (speed < 0 || speed > 255) {
        invalidateControlSession();
        server.send(400, "text/plain", "Invalid speed; control stopped");
        return;
    }

    // 升降电机由第二块 TB6612FNG 控制；其 PWM/STBY 已固定接 3.3V。
    // 不改变行走电机速度或方向状态。
    if (command == "lift_up") {
        liftMotorUp();
        server.send(200, "text/plain", "LIFT UP OK");
        return;
    }
    if (command == "lift_down") {
        liftMotorDown();
        server.send(200, "text/plain", "LIFT DOWN OK");
        return;
    }

    motionSetSpeed(speed);

    // 所有参数校验通过后才使能行走电机驱动器
    motorSetStandby(true);

    if (command == "forward") {
        motionForward();
    }
    else if (command == "backward") {
        motionBackward();
    }
    else if (command == "left") {
        motionTurnLeft();
    }
    else if (command == "right") {
        motionTurnRight();
    }

    server.send(
        200,
        "text/plain",
        "COMMAND OK"
    );
}

// =====================================================
// 初始化 Wi-Fi 和网页服务器
// =====================================================

bool wifiControlBegin() {

    wifiReady = false;

    WiFi.mode(WIFI_AP);

    bool apStarted = WiFi.softAP(
        WIFI_SSID,
        WIFI_PASSWORD
    );

    if (!apStarted) {
        Serial.println("[WIFI] AP start failed!");
        return false;
    }

    // 首页
    server.on("/", HTTP_GET, []() {
        server.send_P(
            200,
            "text/html; charset=utf-8",
            WEB_PAGE
        );
    });

    // API 接口
    server.on("/api/control/sequence", HTTP_GET, handleControlSequence);
    server.on("/api/control", HTTP_POST, handleControl);

    server.on(
        "/api/arm",
        HTTP_POST,
        handleArm
    );

    server.on(
        "/api/heartbeat",
        HTTP_POST,
        handleHeartbeat
    );

    server.on(
        "/api/stop",
        HTTP_POST,
        handleStop
    );

    server.on(
        "/api/command",
        HTTP_POST,
        handleCommand
    );

    server.on(
        "/api/status",
        HTTP_GET,
        handleStatus
    );

    server.on(
        "/api/encoder/reset",
        HTTP_POST,
        handleEncoderReset
    );

    server.onNotFound([]() {
        server.send(
            404,
            "text/plain",
            "Not Found"
        );
    });

    server.begin();

    wifiReady = true;

    Serial.println("[WIFI] Access point started.");
    Serial.print("[WIFI] SSID: ");
    Serial.println(WIFI_SSID);

    Serial.print("[WIFI] IP: ");
    Serial.println(WiFi.softAPIP());

    return true;
}

// =====================================================
// 主循环调用
// =====================================================

void wifiControlUpdate() {

    if (wifiReady) {
        // 先检查超时，再处理新请求；过期会话必须重新按方向键建立
        if (controlArmed && safetyIsTimedOut()) {
            invalidateControlSession();
        }

        server.handleClient();
    }
}

// =====================================================
// 查询 Wi-Fi 状态
// =====================================================

bool wifiControlIsReady() {
    return wifiReady;
}
