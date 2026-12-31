(() => {
  "use strict";

  const REPOSITORY = "MrRandomGuy-WEBSIM/ProjectSydney";
  const V86_BUILD_BASE = "https://cdn.jsdelivr.net/npm/v86@0.5.530/build/";
  const RELEASE_API = "https://api.github.com/repos/" + REPOSITORY + "/releases/tags/latest";
  const DISK_SIZE = 32 * 1024 * 1024;

  const $ = id => document.getElementById(id);
  const screen = $("screen");
  const screenText = screen.querySelector(".v86-text-screen");
  const screenCanvas = screen.querySelector(".v86-graphical-screen");
  const placeholder = $("screen-placeholder");
  const statusDetail = $("status-detail");
  const statusLight = $("status-light");
  const progress = $("startup-progress");
  const progressLabel = $("progress-label");
  const buildInfo = $("build-info");
  const startButton = $("start-button");
  const pauseButton = $("pause-button");
  const restartButton = $("restart-button");
  const fullscreenButton = $("fullscreen-button");

  let emulator = null;
  let diskImages = null;
  let state = "checking";
  let startupToken = 0;
  let lastProgressAt = 0;
  let clockTimer = null;

  function setStatus(message, status = "working") {
    statusDetail.textContent = message;
    statusLight.classList.toggle("ready", status === "ready");
    statusLight.classList.toggle("error", status === "error");
    statusLight.classList.toggle("working", status === "working");
  }

  function setProgress(value, label) {
    const bounded = Math.max(0, Math.min(100, Number(value) || 0));
    progress.value = bounded;
    progressLabel.textContent = label || Math.round(bounded) + "%";
    progress.classList.toggle("indeterminate", value === null);
    if (value === null) progress.removeAttribute("value");
    else progress.value = bounded;
  }

  function formatBytes(bytes) {
    const units = ["B", "KB", "MB", "GB"];
    let amount = Math.max(0, Number(bytes) || 0);
    let unit = 0;
    while (amount >= 1024 && unit < units.length - 1) {
      amount /= 1024;
      unit += 1;
    }
    return amount.toFixed(unit === 0 ? 0 : 1) + " " + units[unit];
  }

  function updateControls() {
    const canStart = Boolean(diskImages) && (state === "ready" || state === "paused" || state === "stopped");
    startButton.disabled = !canStart;
    pauseButton.disabled = !emulator || (state !== "running" && state !== "paused");
    pauseButton.textContent = state === "paused" ? "Resume" : "Pause";
    restartButton.disabled = !diskImages || state === "checking" || state === "downloading" || state === "initialising";
    fullscreenButton.textContent = document.fullscreenElement ? "Exit full screen" : "Full screen";
  }

  function showError(message) {
    state = "error";
    setStatus(message, "error");
    setProgress(0, "Error");
    buildInfo.textContent = "The virtual computer could not start";
    const note = document.createElement("div");
    note.className = "error-note";
    note.setAttribute("role", "alert");
    const heading = document.createElement("strong");
    heading.textContent = "Unable to start the x86 virtual computer";
    const detail = document.createElement("p");
    detail.textContent = message;
    const retry = document.createElement("button");
    retry.type = "button";
    retry.textContent = "Try again";
    retry.addEventListener("click", () => initialise(true));
    note.append(heading, detail, retry);
    screen.replaceChildren(note);
    updateControls();
  }

  async function fetchWithTimeout(url, options = {}, timeoutMs = 20000) {
    const controller = new AbortController();
    const timeout = setTimeout(() => controller.abort(), timeoutMs);
    try {
      return await fetch(url, { ...options, signal: controller.signal });
    } finally {
      clearTimeout(timeout);
    }
  }

  async function findLatestImages() {
    let lastError = "The latest release does not contain both required disk images.";
    for (let attempt = 1; attempt <= 5; attempt += 1) {
      setStatus(attempt === 1 ? "Checking the latest build…" : "Retrying the latest build lookup (" + attempt + "/5)…");
      setProgress(null, "Checking");
      try {
        const response = await fetchWithTimeout(RELEASE_API, {
          headers: { Accept: "application/vnd.github+json" },
          cache: "no-store"
        });
        if (!response.ok) {
          lastError = "GitHub returned HTTP " + response.status + " while checking the latest build.";
          if (response.status !== 404 && response.status < 500) throw new Error(lastError);
        } else {
          const release = await response.json();
          const assets = Array.isArray(release.assets) ? release.assets : [];
          const iso = assets.find(asset => asset.name === "Windows96.iso" && asset.state === "uploaded");
          const disk = assets.find(asset => asset.name === "Windows96-data.img" && asset.state === "uploaded");
          if (iso && disk) {
            return {
              isoUrl: iso.browser_download_url,
              diskUrl: disk.browser_download_url,
              isoSize: iso.size || 0,
              diskSize: disk.size || DISK_SIZE,
              tag: release.tag_name || "latest"
            };
          }
          lastError = "The latest release is still publishing its ISO and disk image.";
        }
      } catch (error) {
        if (error && error.name === "AbortError") lastError = "GitHub took too long to respond.";
        else if (error instanceof TypeError) lastError = "Could not connect to GitHub. Check the internet connection.";
        else if (error && error.message) lastError = error.message;
        if (lastError.startsWith("GitHub returned HTTP") && !lastError.includes("HTTP 404") && !lastError.includes("HTTP 5")) {
          throw new Error(lastError);
        }
      }
      if (attempt < 5) await new Promise(resolve => setTimeout(resolve, 2500));
    }
    throw new Error(lastError + " Please try again.");
  }

  function restoreScreen() {
    screen.replaceChildren(placeholder, screenText, screenCanvas);
    placeholder.hidden = true;
    screenText.textContent = "";
    screenCanvas.style.display = "block";
  }

  function handleDownloadProgress(event, token) {
    if (token !== startupToken || state === "error" || !event) return;
    state = "downloading";
    lastProgressAt = Date.now();
    const name = event.file_name || "emulator resource";
    const loaded = Math.max(0, Number(event.loaded) || 0);
    const total = Math.max(0, Number(event.total) || 0);
    if (event.lengthComputable && total > 0) {
      const percent = Math.min(99, Math.round((loaded / total) * 100));
      setStatus("Initialising — downloading " + name + " (" + formatBytes(loaded) + " of " + formatBytes(total) + ")");
      setProgress(percent, percent + "%");
    } else {
      setStatus("Initialising — downloading " + name + " (" + formatBytes(loaded) + " received)");
      setProgress(null, formatBytes(loaded));
    }
    updateControls();
  }

  function attachEmulatorListeners(instance, token) {
    instance.add_listener("download-progress", event => handleDownloadProgress(event, token));
    instance.add_listener("download-error", error => {
      if (token !== startupToken) return;
      const name = error && error.file_name ? error.file_name : "a required emulator file";
      showError("The download of " + name + " failed. Check the connection and try again.");
    });
    instance.add_listener("emulator-ready", () => {
      if (token !== startupToken) return;
      state = "ready";
      setStatus("The x86 machine is ready.", "ready");
      setProgress(100, "Ready");
      updateControls();
    });
    instance.add_listener("emulator-started", () => {
      if (token !== startupToken) return;
      state = "running";
      setStatus("The x86 virtual computer is running.", "ready");
      setProgress(100, "Running");
      updateControls();
    });
    instance.add_listener("emulator-stopped", () => {
      if (token !== startupToken || state === "error") return;
      if (state === "paused") return;
      state = "stopped";
      setStatus("The virtual computer has stopped.");
      updateControls();
    });
  }

  async function initialise(forceRefresh = false) {
    const token = ++startupToken;
    if (emulator) {
      try { emulator.destroy(); } catch (_) {}
      emulator = null;
    }
    state = "checking";
    updateControls();
    restoreScreen();
    setStatus("Preparing the x86 virtual computer…");
    setProgress(null, "Preparing");

    try {
      if (forceRefresh || !diskImages) diskImages = await findLatestImages();
      if (token !== startupToken) return;
      buildInfo.textContent = "Latest build · ISO " + formatBytes(diskImages.isoSize) +
        " · disk " + formatBytes(diskImages.diskSize);
      const V86Constructor = window.V86 || window.V86Starter;
      if (typeof V86Constructor !== "function") {
        throw new Error("The v86 emulator library did not load. Check CDN access and try again.");
      }

      state = "initialising";
      setStatus("Initialising the x86 machine — loading BIOS, WebAssembly and disk images…");
      setProgress(null, "Initialising");
      updateControls();

      const instance = new V86Constructor({
        wasm_path: V86_BUILD_BASE + "v86.wasm",
        memory_size: 128 * 1024 * 1024,
        vga_memory_size: 8 * 1024 * 1024,
        screen_container: screen,
        bios: { url: "https://raw.githubusercontent.com/copy/v86/master/bios/seabios.bin" },
        vga_bios: { url: "https://raw.githubusercontent.com/copy/v86/master/bios/vgabios.bin" },
        cdrom: { url: diskImages.isoUrl },
        hda: { url: diskImages.diskUrl, async: true, size: diskImages.diskSize || DISK_SIZE },
        boot_order: 0x213,
        autostart: true,
        disable_speaker: false
      });
      if (token !== startupToken) {
        try { instance.destroy(); } catch (_) {}
        return;
      }
      emulator = instance;
      attachEmulatorListeners(instance, token);
      updateControls();
    } catch (error) {
      if (token !== startupToken) return;
      showError(error && error.message ? error.message : String(error));
    }
  }

  function startOrResume() {
    if (!emulator) {
      if (diskImages) initialise();
      return;
    }
    if (state === "paused" || state === "stopped" || state === "ready") {
      try {
        emulator.run();
        state = "running";
        setStatus("The x86 virtual computer is running.", "ready");
        setProgress(100, "Running");
      } catch (error) {
        showError("Could not resume the virtual computer: " + error.message);
      }
      updateControls();
    }
  }

  function pauseMachine() {
    if (!emulator || state !== "running") return;
    try {
      emulator.stop();
      state = "paused";
      setStatus("The virtual computer is paused.");
      updateControls();
    } catch (error) {
      showError("Could not pause the virtual computer: " + error.message);
    }
  }

  function shutdownMachine() {
    ++startupToken;
    if (emulator) {
      try { emulator.stop(); emulator.destroy(); } catch (_) {}
      emulator = null;
    }
    state = "stopped";
    setStatus("The virtual computer is shut down.");
    setProgress(0, "Stopped");
    screen.replaceChildren(placeholder);
    placeholder.hidden = false;
    updateControls();
  }

  async function toggleFullscreen() {
    try {
      if (document.fullscreenElement) await document.exitFullscreen();
      else await $("screen").requestFullscreen();
    } catch (error) {
      setStatus("Full screen is not available in this browser.");
    }
    updateControls();
  }

  function runAction(action) {
    document.querySelectorAll(".menu[open], .start-menu details[open]").forEach(menu => menu.removeAttribute("open"));
    switch (action) {
      case "start": startOrResume(); break;
      case "pause": pauseMachine(); break;
      case "restart": initialise(); break;
      case "shutdown": shutdownMachine(); break;
      case "fullscreen": toggleFullscreen(); break;
      case "fit":
        screen.classList.toggle("fit-screen");
        break;
      case "maximise":
        document.querySelector(".app-window").classList.toggle("maximised");
        break;
      case "minimise":
        document.querySelector(".app-window").classList.toggle("minimised");
        break;
      case "close":
        shutdownMachine();
        break;
      case "computer":
        setStatus("My Computer — the virtual machine display is in this window.");
        break;
      case "inbox":
        setStatus("Inbox is a desktop shortcut placeholder.");
        break;
      case "documents":
        setStatus("My Documents is a desktop shortcut placeholder.");
        break;
    }
  }

  document.addEventListener("click", event => {
    const action = event.target.closest("[data-action]");
    if (action) runAction(action.dataset.action);
  });
  startButton.addEventListener("click", startOrResume);
  pauseButton.addEventListener("click", pauseMachine);
  restartButton.addEventListener("click", () => initialise());
  fullscreenButton.addEventListener("click", toggleFullscreen);
  document.addEventListener("fullscreenchange", updateControls);

  window.addEventListener("error", event => {
    if (event.target && event.target.tagName === "SCRIPT" &&
        event.target.src.includes("libv86")) {
      showError("The v86 emulator library could not be downloaded. Check CDN access and try again.");
    }
  }, true);

  window.addEventListener("unhandledrejection", event => {
    if (state === "initialising" || state === "downloading") {
      const reason = event.reason;
      showError("The x86 emulator failed during startup: " +
        (reason && reason.message ? reason.message : String(reason)));
    }
  });

  function updateClock() {
    $("clock").textContent = new Intl.DateTimeFormat(undefined, {
      hour: "2-digit", minute: "2-digit"
    }).format(new Date());
  }

  updateClock();
  clockTimer = window.setInterval(updateClock, 30000);
  initialise();
})();
