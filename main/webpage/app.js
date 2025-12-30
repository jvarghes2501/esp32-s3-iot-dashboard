/**
 * Add gobals here
 */
var seconds = null;
var otaTimerVar = null;

/**
 * Initialize functions here.
 */
$(document).ready(function () {
  getUpdateStatus();
  getSensorData();
  getWifiStatus();
  // Update sensor data every 30 seconds
  setInterval(getSensorData, 5000);
  // Update WiFi status every 10 seconds
  setInterval(getWifiStatus, 10000);
});

/**
 * Gets file name and size for display on the web page.
 */
function getFileInfo() {
  var x = document.getElementById("selected_file");
  var file = x.files[0];

  document.getElementById("file_info").innerHTML =
    "<h4>File: " + file.name + "<br>" + "Size: " + file.size + " bytes</h4>";
}

/**
 * Handles the firmware update.
 */
function updateFirmware() {
  // Form Data
  var formData = new FormData();
  var fileSelect = document.getElementById("selected_file");

  if (fileSelect.files && fileSelect.files.length == 1) {
    var file = fileSelect.files[0];
    formData.set("file", file, file.name);
    var statusElement = document.getElementById("ota_update_status");
    statusElement.innerHTML =
      "Uploading " + file.name + ", Firmware Update in Progress...";
    statusElement.className = "status-message status-uploading";

    // Http Request
    var request = new XMLHttpRequest();

    request.upload.addEventListener("progress", updateProgress);
    request.open("POST", "/OTAupdate");
    request.responseType = "blob";
    request.send(formData);
  } else {
    var statusElement = document.getElementById("ota_update_status");
    statusElement.innerHTML = "Please select a file first";
    statusElement.className = "status-message status-error";
    setTimeout(function () {
      statusElement.innerHTML = "";
      statusElement.className = "status-message";
    }, 3000);
  }
}

/**
 * Progress on transfers from the server to the client (downloads).
 */
function updateProgress(oEvent) {
  if (oEvent.lengthComputable) {
    getUpdateStatus();
  } else {
    window.alert("total size is unknown");
  }
}

/**
 * Posts the firmware udpate status.
 */
function getUpdateStatus() {
  var xhr = new XMLHttpRequest();
  var requestURL = "/OTAstatus";
  xhr.open("POST", requestURL, false);
  xhr.send("ota_update_status");

  if (xhr.readyState == 4 && xhr.status == 200) {
    var response = JSON.parse(xhr.responseText);

    document.getElementById("latest_firmware").innerHTML =
      response.compile_date + " - " + response.compile_time;

    var statusElement = document.getElementById("ota_update_status");

    // If flashing was complete it will return a 1, else -1
    // A return of 0 is just for information on the Latest Firmware request
    if (response.ota_update_status == 1) {
      statusElement.innerHTML =
        "✅ Firmware update successful! Device will reboot...";
      statusElement.className = "status-message status-success";
      // Set the countdown timer time
      seconds = 10;
      // Start the countdown timer
      otaRebootTimer();
    } else if (response.ota_update_status == -1) {
      statusElement.innerHTML = "❌ Upload Error! Please try again.";
      statusElement.className = "status-message status-error";
    } else {
      // Clear any previous status messages for status 0
      statusElement.innerHTML = "";
      statusElement.className = "status-message";
    }
  }
}

/**
 * Displays the reboot countdown.
 */
function otaRebootTimer() {
  var statusElement = document.getElementById("ota_update_status");
  statusElement.innerHTML =
    "🔄 OTA Firmware Update Complete. This page will close shortly, Rebooting in: " +
    seconds;
  statusElement.className = "status-message status-countdown";

  if (--seconds == 0) {
    clearTimeout(otaTimerVar);
    statusElement.innerHTML = "🔄 Rebooting device...";
    statusElement.className = "status-message status-rebooting";
    setTimeout(function () {
      window.location.reload();
    }, 1000);
  } else {
    otaTimerVar = setTimeout(otaRebootTimer, 1000);
  }
}

/**
 * Fetches and displays sensor data (temperature and humidity).
 */
function getSensorData() {
  var xhr = new XMLHttpRequest();
  var requestURL = "/sensordata";
  xhr.open("GET", requestURL, true);
  xhr.onreadystatechange = function () {
    if (xhr.readyState == 4 && xhr.status == 200) {
      try {
        var response = JSON.parse(xhr.responseText);
        document.getElementById("temperature").innerHTML =
          response.temperature.toFixed(1) + " °C";
        document.getElementById("humidity").innerHTML =
          response.humidity.toFixed(1) + " %";
      } catch (e) {
        console.error("Error parsing sensor data:", e);
        document.getElementById("temperature").innerHTML = "-- °C";
        document.getElementById("humidity").innerHTML = "-- %";
      }
    } else if (xhr.readyState == 4) {
      console.error("Failed to fetch sensor data:", xhr.status);
      document.getElementById("temperature").innerHTML = "-- °C";
      document.getElementById("humidity").innerHTML = "-- %";
    }
  };
  xhr.send();
}

/**
 * Connects to a WiFi network using provided SSID and password.
 */
function connectToWifi() {
  var ssid = document.getElementById("ssid").value;
  var password = document.getElementById("password").value;

  if (!ssid || !password) {
    var statusElement = document.getElementById("wifi_status");
    statusElement.innerHTML = "Please enter both SSID and password";
    statusElement.className = "status-message status-error";
    setTimeout(function () {
      statusElement.innerHTML = "";
      statusElement.className = "status-message";
    }, 3000);
    return;
  }

  var statusElement = document.getElementById("wifi_status");
  statusElement.innerHTML = "Connecting to " + ssid + "...";
  statusElement.className = "status-message status-uploading";

  var xhr = new XMLHttpRequest();
  var requestURL = "/connectwifi";
  xhr.open("POST", requestURL, true);
  xhr.setRequestHeader("Content-Type", "application/json");

  xhr.onreadystatechange = function () {
    if (xhr.readyState == 4) {
      if (xhr.status == 200) {
        try {
          var response = JSON.parse(xhr.responseText);
          if (response.status === "success") {
            statusElement.innerHTML = "✅ Connected to " + ssid + " successfully!";
            statusElement.className = "status-message status-success";
            setTimeout(function () {
              statusElement.innerHTML = "";
              statusElement.className = "status-message";
            }, 5000);
          } else {
            statusElement.innerHTML = "❌ Failed to connect: " + response.message;
            statusElement.className = "status-message status-error";
          }
        } catch (e) {
          statusElement.innerHTML = "❌ Error parsing response";
          statusElement.className = "status-message status-error";
        }
      } else {
        statusElement.innerHTML = "❌ Connection failed";
        statusElement.className = "status-message status-error";
      }
    }
  };

  var data = JSON.stringify({ ssid: ssid, password: password });
  xhr.send(data);
}

/**
 * Fetches and displays the current WiFi connection status.
 */
function getWifiStatus() {
  var xhr = new XMLHttpRequest();
  var requestURL = "/wifistatus";
  xhr.open("GET", requestURL, true);
  xhr.onreadystatechange = function () {
    if (xhr.readyState == 4 && xhr.status == 200) {
      try {
        var response = JSON.parse(xhr.responseText);
        document.getElementById("connection_status").innerHTML = response.status;
        document.getElementById("connected_ssid").innerHTML = response.ssid || "-";
        if (response.rssi !== 0) {
          document.getElementById("signal_strength").innerHTML = response.rssi + " dBm";
        } else {
          document.getElementById("signal_strength").innerHTML = "-";
        }
      } catch (e) {
        console.error("Error parsing WiFi status:", e);
        document.getElementById("connection_status").innerHTML = "Error";
        document.getElementById("connected_ssid").innerHTML = "-";
        document.getElementById("signal_strength").innerHTML = "-";
      }
    } else if (xhr.readyState == 4) {
      console.error("Failed to fetch WiFi status:", xhr.status);
      document.getElementById("connection_status").innerHTML = "Error";
      document.getElementById("connected_ssid").innerHTML = "-";
      document.getElementById("signal_strength").innerHTML = "-";
    }
  };
  xhr.send();
}
