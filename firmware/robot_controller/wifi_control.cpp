
#include "wifi_control.h"

#include <WiFi.h>
#include <WebServer.h>

#include "motor.h"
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
let busy = false;
let statusRequestInFlight = false;

async function postData(url, data = {}) {
    const body = new URLSearchParams(data);

    const response = await fetch(url, {
        cache: "no-store",
        method: "POST",
        headers: {
            "Content-Type":
                "application/x-www-form-urlencoded"
        },
        body: body.toString()
    });

    if (!response.ok) {
        throw new Error("HTTP " + response.status);
    }

    return response;
}

// 发送心跳
let activeSession = null;

async function sendHeartbeat() {
    if (activeSession === null) throw new Error("控制会话已失效");
    await postData("/api/heartbeat", { session: activeSession });
}

// 停止运动
async function stopMotion() {
    activeCommand = null;
    activeSession = null;

    if (heartbeatTimer !== null) {
        clearInterval(heartbeatTimer);
        heartbeatTimer = null;
    }

    try {
        await postData("/api/stop");
    } catch (error) {
        console.log("停止请求失败", error);
    }
}

// 开始运动
async function startMotion(command) {
    if (busy || activeCommand !== null) {
        return;
    }

    busy = true;
    activeCommand = command;

    try {
        // 每次按下方向键都建立新控制会话，防止旧请求在停止后继续生效
        const armResponse = await postData("/api/arm");
        const sessionText = await armResponse.text();
        activeSession = sessionText;

        if (activeCommand !== command) {
            await stopMotion();
            return;
        }

        await sendHeartbeat();

        if (activeCommand !== command) {
            await stopMotion();
            return;
        }

        await postData("/api/command", {
            cmd: command,
            speed: document.getElementById("speed").value,
            session: activeSession
        });

        if (activeCommand !== command) {
            return;
        }

        heartbeatTimer = setInterval(() => {
            sendHeartbeat().catch(() => {
                stopMotion();
            });
        }, 150);

    } catch (error) {
        console.log("运动请求失败", error);
        await stopMotion();
    } finally {
        busy = false;
    }
}

// 方向按钮：按住开始，松开停止
document.querySelectorAll("[data-cmd]").forEach(button => {

    button.addEventListener("pointerdown", event => {
        event.preventDefault();

        // 捕获当前指针：移出按钮后，松开事件仍会送回该按钮
        if (button.setPointerCapture) {
            button.setPointerCapture(event.pointerId);
        }

        startMotion(button.dataset.cmd);
    });

    button.addEventListener("pointerup", event => {
        event.preventDefault();
        stopMotion();
    });

    button.addEventListener("pointercancel", stopMotion);
});

// 停止按钮
document.getElementById("stopButton")
    .addEventListener("click", stopMotion);

// 页面失去焦点时停车
window.addEventListener("blur", stopMotion);

document.addEventListener("visibilitychange", () => {
    if (document.hidden) {
        stopMotion();
    }
});

// 速度设置
const speedSlider = document.getElementById("speed");

speedSlider.addEventListener("input", () => {
    document.getElementById("speedValue").textContent =
        speedSlider.value;
});

// 状态刷新
async function updateStatus() {
    if (statusRequestInFlight) return;
    statusRequestInFlight = true;
    try {
        const response = await fetch("/api/status", { cache: "no-store" });
        if (!response.ok) throw new Error("HTTP " + response.status);
        const data = await response.json();

        document.getElementById("wifi").textContent =
            data.wifi ? "热点运行中" : "热点异常";

        document.getElementById("safety").textContent =
            data.safe ? "心跳有效，可接收运动指令" : "安全锁定 / 等待心跳";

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

document.getElementById("resetEncoderButton")
    .addEventListener("click", async () => {
        try {
            await postData("/api/encoder/reset");
            await updateStatus();
        } catch (error) {
            console.log("编码器清零失败", error);
        }
    });

setInterval(updateStatus, 500);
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

static void handleArm() {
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

    if (!requestHasCurrentSession() || safetyIsTimedOut()) {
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

    invalidateControlSession();

    server.send(
        200,
        "text/plain",
        "STOPPED"
    );
}

// =====================================================
// 运动指令接口
// =====================================================

static void handleCommand() {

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
        command != "left" && command != "right") {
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

    motionSetSpeed(speed);

    // 所有参数校验通过后才使能驱动器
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
