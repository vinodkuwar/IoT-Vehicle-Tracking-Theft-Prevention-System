
(function () {
  "use strict";

  const topics = {
    data: "vehicle/demo-001/data",
    status: "vehicle/demo-001/status",
    control: "vehicle/demo-001/control",
    alert: "vehicle/demo-001/alert"
  };

  const brokerUrl = "wss://broker.hivemq.com:8884/mqtt";

  // Nellore, Andhra Pradesh
  const initialLat = 14.4426;
  const initialLon = 79.9865;

  const map = L.map("map").setView([initialLat, initialLon], 15);

  L.tileLayer("https://{s}.tile.openstreetmap.org/{z}/{x}/{y}.png", {
    maxZoom: 19,
    attribution: "&copy; OpenStreetMap contributors"
  }).addTo(map);

  const geofence = L.circle([initialLat, initialLon], {
    radius: 500,
    color: "#37b7ff",
    fillColor: "#37b7ff",
    fillOpacity: 0.08
  }).addTo(map);

  const vehicleMarker = L.marker([initialLat, initialLon]).addTo(map);

  const connectionDot = document.getElementById("connectionDot");
  const connectionText = document.getElementById("connectionText");
  const alertsElement = document.getElementById("alerts");
  const vehicleState = document.getElementById("vehicleState");

  let lastVehicleMessage = 0;

  function setConnection(state, text) {
    connectionDot.className = "dot " + state;
    connectionText.textContent = text;
  }

  function setVehicleState(state) {
    vehicleState.textContent = state;

    vehicleState.style.color =
      state === "THEFT_ALERT" ? "#ff5d73" :
      state === "UNLOCKED" ? "#ffc857" : "#45d483";
  }

  function formatTime(value) {
    return new Date().toLocaleTimeString();
  }

  function addAlert(alert) {
    const empty = alertsElement.querySelector(".empty");
    if (empty) empty.remove();

    const severity = String(alert.severity || "info").toLowerCase();

    const row = document.createElement("div");
    row.className = "alert " + severity;

    const badge = document.createElement("span");
    badge.className = "badge";
    badge.textContent = severity;

    const message = document.createElement("div");
    message.textContent = String(alert.message || alert.type || "Alert");

    const time = document.createElement("time");
    time.textContent = formatTime(alert.timestamp);

    row.append(badge, message, time);
    alertsElement.prepend(row);

    while (alertsElement.children.length > 30) {
      alertsElement.lastElementChild.remove();
    }
  }

  function parsePayload(payload) {
    try {
      return JSON.parse(payload.toString());
    } catch (error) {
      console.error("Invalid MQTT JSON", error);
      return null;
    }
  }

  const clientId =
    "vehicle-dashboard-" + Math.random().toString(16).slice(2);

  const client = mqtt.connect(brokerUrl, {
    clientId,
    clean: true,
    reconnectPeriod: 3000,
    connectTimeout: 10000
  });

  client.on("connect", function () {
    setConnection("connected", "MQTT connected");

    client.subscribe(
      [topics.data, topics.status, topics.alert],
      { qos: 0 },
      function (error) {
        if (error) console.error("Subscription error:", error);
      }
    );
  });

  client.on("reconnect", function () {
    setConnection("", "Reconnecting...");
  });

  client.on("close", function () {
    setConnection("disconnected", "MQTT disconnected");
  });

  client.on("error", function (error) {
    console.error("MQTT error", error);
    setConnection("disconnected", "MQTT connection error");
  });

  client.on("message", function (topic, payload) {
    const message = parsePayload(payload);
    if (!message) return;

    // Fresh telemetry means the vehicle is online.
    if (topic === topics.data) {
      lastVehicleMessage = Date.now();

      const lat = Number(message.lat);
      const lon = Number(message.lon);

      if (Number.isFinite(lat) && Number.isFinite(lon)) {
        vehicleMarker.setLatLng([lat, lon]);
        map.panTo([lat, lon]);

        geofence.setLatLng([lat, lon]);

        geofence.setStyle({
          color: message.geofence ? "#37b7ff" : "#ff5d73",
          fillColor: message.geofence ? "#37b7ff" : "#ff5d73"
        });

        document.getElementById("latitude").textContent =
          lat.toFixed(6);

        document.getElementById("longitude").textContent =
          lon.toFixed(6);
      }

      document.getElementById("speed").textContent =
        Number(message.speed).toFixed(1) + " km/h";

      document.getElementById("battery").textContent =
        Number(message.battery).toFixed(0) + "%";

      document.getElementById("geofence").textContent =
        message.geofence ? "Inside" : "Outside";

      if (message.theftAlert) {
        setVehicleState("THEFT_ALERT");
      } else if (typeof message.locked === "boolean") {
        setVehicleState(message.locked ? "LOCKED" : "UNLOCKED");
      } else {
        setVehicleState("ONLINE");
      }
    }

    // Process vehicle status messages.
    else if (topic === topics.status) {
      lastVehicleMessage = Date.now();

      if (message.state) {
        setVehicleState(String(message.state));
      }
    }

    // Process theft alerts.
    else if (topic === topics.alert) {
      addAlert(message);
    }
  });

  // Mark offline only when fresh vehicle messages stop arriving.
  setInterval(function () {
    if (
      lastVehicleMessage > 0 &&
      Date.now() - lastVehicleMessage > 15000
    ) {
      setVehicleState("OFFLINE");
    }
  }, 3000);

  function publishControl(command) {
    if (!client.connected) {
      setConnection("disconnected", "MQTT unavailable");
      return;
    }

    client.publish(
      topics.control,
      JSON.stringify({ command: command }),
      { qos: 1 }
    );
  }

  document.getElementById("lockButton").addEventListener("click", function () {
    publishControl("LOCK");
  });

  document.getElementById("unlockButton").addEventListener("click", function () {
    publishControl("UNLOCK");
  });

  document.getElementById("theftButton").addEventListener("click", function () {
    publishControl("THEFT_TEST");
  });

  document.getElementById("clearButton").addEventListener("click", function () {
    publishControl("CLEAR_ALERT");
  });

  document.getElementById("clearHistoryButton").addEventListener("click", function () {
    alertsElement.innerHTML = '<p class="empty">No alerts yet.</p>';
  });

})();
