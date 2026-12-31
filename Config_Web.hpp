#ifndef CONFIG_WEB_HPP
#define CONFIG_WEB_HPP

#include <ElegantOTA.h>

void register_config_routes(ELEGANTOTA_WEBSERVER &server, const char *username,
                            const char *password)
{
  const String token = String(esp_random(), HEX) + String(esp_random(), HEX) +
                       String(esp_random(), HEX) + String(esp_random(), HEX);

  server.on("/config", HTTP_GET, [token, username, password](AsyncWebServerRequest *request)
  {
    if (!request->authenticate(username, password))
      return request->requestAuthentication();
    if (!config_ready.load())
      return request->send(503, "text/plain", "Configuration unavailable; check serial log.");

    const uint32_t update_remaining_ms = firmware_update_remaining_ms();
    const bool pairing_pending = pairing_request_pending();
    String peer_list;
    for (size_t i = 0; i < peer_count; ++i)
    {
      if (i > 0)
        peer_list += ", ";
      peer_list += format_mac_address(peer_macs[i]);
    }
    if (peer_list.length() == 0)
      peer_list = "None";

    String page = F(R"HTML(<!doctype html>
<html lang="en">
<head>
  <meta charset="utf-8">
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta name="color-scheme" content="dark">
  <title>Stair lighting configuration</title>
  <style>
    * { box-sizing: border-box; }
    :root { color-scheme: dark; font-family: system-ui, -apple-system, sans-serif; }
    body {
      margin: 0; min-height: 100vh; display: flex; flex-direction: column;
      color: #eef4e8; background: radial-gradient(ellipse at 75% 0%, #243b19 0%, #101610 45%, #0b100d 100%);
    }
    .shell { width: min(100% - 40px, 960px); margin: 0 auto; }
    header { border-bottom: 1px solid #29362a; }
    .topbar { min-height: 76px; display: flex; align-items: center; justify-content: space-between; gap: 16px; }
    .brand { display: flex; align-items: center; gap: 12px; font-size: .88rem; font-weight: 750; letter-spacing: .04em; }
    .brand-mark {
      width: 36px; height: 36px; display: grid; place-items: center; border-radius: 11px;
      color: #14200b; background: #b7f54a;
    }
    .brand-mark svg { width: 21px; height: 21px; }
    .badge { color: #c1d0b8; font-size: .75rem; border: 1px solid #3b5034; border-radius: 99px; padding: 7px 11px; white-space: nowrap; }
    .badge::before { content: ""; display: inline-block; width: 6px; height: 6px; margin-right: 7px; border-radius: 50%; background: #b7f54a; vertical-align: middle; }
    main { flex: 1; padding: 20px 0 64px; }
    h1 { margin: 14px 0 10px; font-size: clamp(2rem, 6vw, 3.3rem); line-height: 1.08; letter-spacing: -.045em; }
    .intro { max-width: 470px; margin: 0; color: #a4b39e; line-height: 1.6; }
    .device-mac { margin: 12px 0 0; color: #a4b39e; font-size: .85rem; }
    .device-mac code { color: #d3fba5; font: inherit; font-variant-numeric: tabular-nums; }
    .card { max-width: 610px; margin-top: 40px; padding: 30px; border: 1px solid #344432; border-radius: 20px; background: #172019; box-shadow: 0 18px 55px #0005; }
    .card-heading { display: flex; gap: 14px; align-items: flex-start; }
    .icon { display: grid; place-items: center; flex: none; width: 42px; height: 42px; border: 1px solid #405b30; border-radius: 12px; color: #b7f54a; background: #25371f; }
    .icon svg { width: 21px; height: 21px; }
    h2 { margin: 1px 0 5px; font-size: 1.1rem; letter-spacing: -.02em; }
    .description { margin: 0; color: #a4b39e; font-size: .9rem; line-height: 1.5; }
    .notice { margin: 24px 0 0; padding: 13px 15px; border: 1px solid #5b8730; border-radius: 10px; color: #d3fba5; background: #253b1c; font-size: .9rem; }
    form { margin-top: 30px; }
    .field-label { display: block; margin: 24px 0 10px; font-size: .9rem; font-weight: 750; }
    .input-wrap { position: relative; }
    input[type=number] {
      width: 100%; padding: 15px 86px 15px 16px; border: 1px solid #42523e; border-radius: 11px;
      outline: none; background: #0e1610; color: #f3faed; font: inherit; font-size: 1.15rem;
    }
    input[type=number]:focus-visible { border-color: #b7f54a; box-shadow: 0 0 0 3px #b7f54333; }
    .unit { position: absolute; right: 16px; top: 50%; transform: translateY(-50%); color: #94a68d; font-size: .82rem; pointer-events: none; }
    .hint { margin: 10px 0 0; color: #a4b39e; font-size: .8rem; line-height: 1.5; }
    .actions { display: flex; align-items: center; justify-content: flex-end; gap: 16px; margin-top: 28px; padding-top: 24px; border-top: 1px solid #344432; }
    button {
      border: 0; border-radius: 10px; padding: 13px 20px; color: #14200b; background: #b7f54a;
      font: inherit; font-size: .9rem; font-weight: 750; cursor: pointer; white-space: nowrap;
    }
    button:hover { background: #c9ff70; }
    button:focus-visible { outline: 3px solid #e1ffb5; outline-offset: 3px; }
    footer { border-top: 1px solid #29362a; color: #899a84; font-size: .76rem; }
    .footer-content { padding: 20px 0; }
    @media (max-width: 520px) {
      .shell { width: calc(100% - 32px); }
      .topbar { min-height: 66px; flex-wrap: wrap; padding: 12px 0; gap: 8px; }
      main { padding: 24px 0 48px; }
      .card { margin-top: 30px; padding: 22px; }
      .actions { align-items: stretch; flex-direction: column; }
      button { width: 100%; }
    }
  </style>
</head>
<body>
  <header>
    <div class="shell topbar">
      <div class="brand">
        <span class="brand-mark" aria-hidden="true"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M4 19h5v-4h5v-4h5V7"/></svg></span>
        COB LED STAIRS
      </div>
      <span class="badge">Setup mode &middot; <span id="update-countdown" data-remaining-ms=")HTML");
    page += String(update_remaining_ms);
    page += F(R"HTML(">Countdown requires JavaScript</span></span>
    </div>
  </header>
  <main class="shell">
    <h1>Configure your stairs</h1>
    <p class="intro">Saved to the device and kept after restart</p>
    <p class="device-mac">Device MAC: <code>)HTML");
    page += String(device_mac_address);
    page += F(R"HTML(</code></p>
    <p class="device-mac">Paired peers ()HTML");
    page += String(peer_count);
    page += F("/");
    page += String(MAX_PEERS);
    page += F(R"HTML(): <code>)HTML");
    page += peer_list;
    page += F(R"HTML(</code></p>
    <section class="card" aria-labelledby="lighting-title">
      <div class="card-heading">
        <span class="icon" aria-hidden="true"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="8"/><path d="M12 7v5l3 2"/></svg></span>
        <div><h2 id="lighting-title">Lighting settings</h2><p class="description">Configure duration, brightness and fade timing</p></div>
      </div>)HTML");
    if (request->hasParam("saved"))
      page += F("<p class=\"notice\" role=\"status\">Configuration saved.</p>");
    page += F(R"HTML(
      <form id="config-form" method="post" action="/config">
        <label for="max_enable_s">Lighting duration</label>
        <div class="input-wrap">
          <input id="max_enable_s" name="max_enable_s" type="number" min="1" max="600" required aria-describedby="duration-hint" value=")HTML");
    page += String(config_max_enable_s);
    page += F(R"HTML(">
          <span class="unit">seconds</span>
        </div>
        <p class="hint" id="duration-hint">Choose a value between 1 and 600 seconds</p>
        <label class="field-label" for="max_bright">Maximum brightness</label>
        <div class="input-wrap">
          <input id="max_bright" name="max_bright" type="number" min="1" max="255" required aria-describedby="brightness-hint" value=")HTML");
    page += String(config_max_bright);
    page += F(R"HTML(">
          <span class="unit">PWM</span>
        </div>
        <p class="hint" id="brightness-hint">Choose a value between 1 and 255; 255 is full brightness</p>
        <label class="field-label" for="turn_on_delay_ms">Fade-in step delay</label>
        <div class="input-wrap">
          <input id="turn_on_delay_ms" name="turn_on_delay_ms" type="number" min="1" max="255" required aria-describedby="fade-in-hint" value=")HTML");
    page += String(config_turn_on_delay_ms);
    page += F(R"HTML(">
          <span class="unit">ms / step</span>
        </div>
        <p class="hint" id="fade-in-hint">Choose a value between 1 and 255 milliseconds per fade-in step</p>
        <label class="field-label" for="turn_off_delay_ms">Fade-out step delay</label>
        <div class="input-wrap">
          <input id="turn_off_delay_ms" name="turn_off_delay_ms" type="number" min="1" max="255" required aria-describedby="fade-out-hint" value=")HTML");
    page += String(config_turn_off_delay_ms);
    page += F(R"HTML(">
          <span class="unit">ms / step</span>
        </div>
        <p class="hint" id="fade-out-hint">Choose a value between 1 and 255 milliseconds per fade-out step</p>
        <input type="hidden" name="token" value=")HTML");
    page += token;
    page += F(R"HTML(">
        <div class="actions">
          <button type="submit">Save changes &rarr;</button>
        </div>
      </form>
    </section>
    <section class="card" aria-labelledby="pairing-title">
      <div class="card-heading">
        <span class="icon" aria-hidden="true"><svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round"><circle cx="12" cy="12" r="8"/><path d="M8 12h8M12 8v8"/></svg></span>
        <div><h2 id="pairing-title">Device pairing</h2><p class="description">Pair with nearby devices for 30 seconds after the setup window ends</p></div>
      </div>)HTML");
    if (pairing_pending)
      page += F("<p class=\"notice\" role=\"status\">Pairing requested. It will start after the setup window ends.</p>");
    page += F(R"HTML(
      <form id="pairing-form" method="post" action="/pairing">
        <input type="hidden" name="token" value=")HTML");
    page += token;
    page += F(R"HTML(">
        <div class="actions">
          <button type="submit")HTML");
    if (update_remaining_ms == 0 || pairing_pending || peer_count >= MAX_PEERS)
      page += F(" disabled");
    page += F(R"HTML(>Request pairing &rarr;</button>
        </div>
      </form>
    </section>
  </main>
  <footer><div class="shell footer-content">COB LED STAIRS &nbsp;&middot;&nbsp; &copy; Mateusz &#346;nioch. All rights reserved.</div></footer>
  <script>
    (() => {
      const countdown = document.getElementById('update-countdown');
      if (countdown.dataset.preview === 'true') {
        countdown.textContent = 'Countdown available on device';
        return;
      }
      const deadline = performance.now() + Number(countdown.dataset.remainingMs);
      let interval;
      const updateCountdown = () => {
        const seconds = Math.max(0, Math.ceil((deadline - performance.now()) / 1000));
        countdown.textContent = seconds > 0 ? `${seconds} s remaining` : 'Setup window ended';
        if (seconds === 0) {
          clearInterval(interval);
          document.querySelectorAll('#config-form input, #config-form button').forEach(control => {
            control.disabled = true;
          });
          document.querySelector('#pairing-form button').disabled = true;
        }
      };
      interval = setInterval(updateCountdown, 250);
      updateCountdown();
      document.addEventListener('visibilitychange', updateCountdown);
    })();
  </script>
</body>
</html>)HTML");

    AsyncWebServerResponse *response = request->beginResponse(200, "text/html; charset=utf-8", page);
    response->addHeader("Cache-Control", "no-store");
    request->send(response);
  });

  server.on("/config", HTTP_POST, [token, username, password](AsyncWebServerRequest *request)
  {
    if (!request->authenticate(username, password))
      return request->requestAuthentication();
    if (!config_ready.load())
      return request->send(503, "text/plain", "Configuration unavailable; check serial log.");
    if (!request->hasParam("token", true) || request->getParam("token", true)->value() != token)
      return request->send(403, "text/plain", "Invalid request token.");
    const char *fields[] = {"max_enable_s", "max_bright", "turn_on_delay_ms", "turn_off_delay_ms"};
    uint16_t values[4];
    for (size_t i = 0; i < 4; ++i)
    {
      if (!request->hasParam(fields[i], true))
        return request->send(400, "text/plain", String("Missing ") + fields[i] + ".");
      const String value = request->getParam(fields[i], true)->value();
      const String range_error = String("Invalid ") + fields[i] +
                                 (i == 0 ? " (expected 1-600 seconds)." : " (expected 1-255).");
      if (value.length() == 0 || value.length() > 3)
        return request->send(400, "text/plain", range_error);
      for (size_t j = 0; j < value.length(); ++j)
      {
        if (value[j] < '0' || value[j] > '9')
          return request->send(400, "text/plain", range_error);
      }
      const unsigned long number = value.toInt();
      if ((i == 0 && (number == 0 || number > MAX_CONFIG_ENABLE_S)) ||
          (i != 0 && (number == 0 || number > 255)))
        return request->send(400, "text/plain", range_error);
      values[i] = static_cast<uint16_t>(number);
    }

    if (!save_config(values[0], values[1], values[2], values[3]))
      return request->send(500, "text/plain", "Failed to save configuration; check serial log.");

    config_sync_pending.store(true);
    request->redirect("/config?saved=1");
  });

  server.on("/pairing", HTTP_POST, [token, username, password](AsyncWebServerRequest *request)
  {
    if (!request->authenticate(username, password))
      return request->requestAuthentication();
    if (!config_ready.load())
      return request->send(503, "text/plain", "Configuration unavailable; check serial log.");
    if (!request->hasParam("token", true) || request->getParam("token", true)->value() != token)
      return request->send(403, "text/plain", "Invalid request token.");
    if (firmware_update_remaining_ms() == 0)
      return request->send(409, "text/plain", "The setup window has ended.");
    if (!request_pairing_window())
      return request->send(409, "text/plain",
                           "Pairing is already requested or the peer limit is reached.");

    request->redirect("/config");
  });

  ElegantOTA.onStart([]()
  {
    config_ready.store(false);
    LittleFS.end();
  });
  ElegantOTA.onEnd([](bool)
  {
    load_config();
  });
}

#endif
