(() => {
  "use strict";

  const REPOSITORY = "MrRandomGuy-WEBSIM/ProjectSydney";
  const ARTIFACT_NAME = "Windows96-ISO";
  const V86_BASE = "https://copy.sh/v86/";
  const API_BASE = "https://api.github.com/repos/" + REPOSITORY;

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
    startButton.disabled = !emulator || running;
    pauseButton.disabled = !emulator || (!running && !paused);
    pauseButton.textContent = paused ? "Resume" : "Pause";
    restartButton.disabled = !diskImages;
  }

  function showError(message) {
    setStatus(message);
    const note = document.createElement("p");
    note.className = "error-note";
    note.textContent = message + " Make sure the latest GitHub Actions run completed successfully and its Windows96-ISO artifact has not expired.";
    screen.replaceChildren(note);
    setControls();
  }

  async function fetchLatestImages() {
    setStatus("Finding the latest Windows 96 build…");
    const response = await fetch(API_BASE + "/actions/artifacts?name=" +
      encodeURIComponent(ARTIFACT_NAME) + "&per_page=100", {
        headers: { Accept: "application/vnd.github+json" },
        cache: "no-store"
      });
    if (!response.ok) {
      throw new Error("GitHub could not list build artifacts (HTTP " + response.status + ").");
    }

    const data = await response.json();
    const artifact = (data.artifacts || [])
      .filter(item => item.name === ARTIFACT_NAME && !item.expired)
      .sort((a, b) => new Date(b.created_at) - new Date(a.created_at))[0];

    if (!artifact) {
      throw new Error("No unexpired Windows96-ISO build artifact was found.");
    }

    setStatus("Downloading the existing build artifact…");
    const archiveResponse = await fetch(artifact.archive_download_url, {
      headers: { Accept: "application/vnd.github+json" },
      cache: "no-store"
    });
    if (!archiveResponse.ok) {
      throw new Error("Could not download the build artifact (HTTP " + archiveResponse.status + ").");
    }

    setStatus("Extracting Windows96.iso and Windows96-data.img…");
    const zip = await JSZip.loadAsync(await archiveResponse.arrayBuffer());
    const files = Object.values(zip.files).filter(file => !file.dir);
    const isoFile = files.find(file => file.name.endsWith("Windows96.iso"));
    const diskFile = files.find(file => file.name.endsWith("Windows96-data.img"));

    if (!isoFile || !diskFile) {
      throw new Error("The latest artifact does not contain both expected disk images.");
    }

    const [isoBuffer, diskBuffer] = await Promise.all([
      isoFile.async("arraybuffer"),
      diskFile.async("arraybuffer")
    ]);
    return { isoBuffer, diskBuffer };
  }

  function startEmulator() {
    if (!diskImages) return;
    if (typeof V86Starter === "undefined") {
      showError("The v86 emulator library could not be loaded.");
      return;
    }

    setStatus("Starting Windows 96…");
    screen.innerHTML = "";
    try {
      emulator = new V86Starter({
        wasm_path: V86_BASE + "build/v86.wasm",
        memory_size: 128 * 1024 * 1024,
        vga_memory_size: 8 * 1024 * 1024,
        screen_container: screen,
        bios: { url: V86_BASE + "bios/seabios.bin" },
        vga_bios: { url: V86_BASE + "bios/vgabios.bin" },
        cdrom: { buffer: diskImages.isoBuffer },
        hda: { buffer: diskImages.diskBuffer },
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
    if (typeof JSZip === "undefined") {
      showError("The ZIP extraction library could not be loaded.");
      return;
    }
    try {
      diskImages = await fetchLatestImages();
      setStatus("Build loaded. Starting emulator…", true);
      startEmulator();
    } catch (error) {
      showError(error.message);
    }
  })();
})();
