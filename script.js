(() => {
  "use strict";

  const REPOSITORY = "MrRandomGuy-WEBSIM/ProjectSydney";
  const V86_BUILD_BASE = "https://cdn.jsdelivr.net/npm/v86@0.5.530/build/";
  const V86_BIOS_BASE = "https://cdn.jsdelivr.net/gh/copy/v86@master/bios/";
  const RELEASE_API = "https://api.github.com/repos/" + REPOSITORY + "/releases/tags/latest";

  const screen = document.getElementById("screen");
  const status = document.getElementById("status");
  const statusDetail = document.getElementById("status-detail");
  const statusLight = document.getElementById("status-light");
  const startButton = document.getElementById("start-button");
  const pauseButton = document.getElementById("pause-button");
  const restartButton = document.getElementById("restart-button");

  let emulator = null;
  let running = false;
  let paused = false;
  let diskImages = null;

  function setStatus(message, ready = false) {
    status.textContent = message;
    statusDetail.textContent = message;
    statusLight.classList.toggle("ready", ready);
  }

  function setControls() {
    startButton.disabled = !diskImages || running;
    pauseButton.disabled = !emulator || (!running && !paused);
    pauseButton.textContent = paused ? "Resume" : "Pause";
    restartButton.disabled = !diskImages;
  }

  function showError(message) {
    setStatus(message);
    const note = document.createElement("p");
    note.className = "error-note";
    note.textContent = message + " Check that the latest GitHub Actions build succeeded and published both release files.";
    screen.replaceChildren(note);
    setControls();
  }

  async function findLatestImages() {
    setStatus("Checking the latest GitHub Release…");
    const response = await fetch(RELEASE_API, {
      headers: { Accept: "application/vnd.github+json" },
      cache: "no-store"
    });
    if (!response.ok) {
      throw new Error("Could not find the latest release (HTTP " + response.status + ").");
    }

    const release = await response.json();
    const assets = release.assets || [];
    const iso = assets.find(asset => asset.name === "Windows96.iso");
    const disk = assets.find(asset => asset.name === "Windows96-data.img");

    if (!iso || !disk) {
      throw new Error("The latest release does not contain both Windows96.iso and Windows96-data.img.");
    }

    return { isoUrl: iso.browser_download_url, diskUrl: disk.browser_download_url };
  }

  function startEmulator() {
    if (!diskImages) return;
    if (typeof V86 === "undefined") {
      showError("The v86 emulator library did not load. Check the browser connection or CDN access.");
      return;
    }

    setStatus("Starting Windows 96…");
    screen.replaceChildren();
    try {
      emulator = new V86({
        wasm_path: V86_BUILD_BASE + "v86.wasm",
        memory_size: 128 * 1024 * 1024,
        vga_memory_size: 8 * 1024 * 1024,
        screen_container: screen,
        bios: { url: V86_BIOS_BASE + "seabios.bin" },
        vga_bios: { url: V86_BIOS_BASE + "vgabios.bin" },
        cdrom: { url: diskImages.isoUrl },
        hda: { url: diskImages.diskUrl },
        boot_order: 0x213,
        autostart: true,
        disable_speaker: false
      });

      emulator.add_listener("emulator-ready", () => {
        running = true;
        paused = false;
        setStatus("Windows 96 is running", true);
        setControls();
      });
      emulator.add_listener("emulator-started", () => {
        running = true;
        paused = false;
        setStatus("Windows 96 is running", true);
        setControls();
      });
      emulator.add_listener("emulator-stopped", () => {
        running = false;
        setStatus(paused ? "Emulator paused" : "Emulator stopped");
        setControls();
      });
      setControls();
    } catch (error) {
      showError("Could not start the emulator: " + error.message);
    }
  }

  startButton.addEventListener("click", () => {
    if (!emulator) {
      startEmulator();
      return;
    }
    emulator.run();
    running = true;
    paused = false;
    setStatus("Windows 96 is running", true);
    setControls();
  });

  pauseButton.addEventListener("click", () => {
    if (!emulator) return;
    if (paused) {
      emulator.run();
      running = true;
      paused = false;
      setStatus("Windows 96 is running", true);
    } else {
      paused = true;
      running = false;
      emulator.stop();
      setStatus("Emulator paused");
    }
    setControls();
  });

  restartButton.addEventListener("click", () => {
    if (emulator) emulator.destroy();
    emulator = null;
    running = false;
    paused = false;
    startEmulator();
  });

  (async () => {
    try {
      diskImages = await findLatestImages();
      setStatus("Latest release found. Starting emulator…", true);
      setControls();
      startEmulator();
    } catch (error) {
      showError(error.message);
    }
  })();
})();
