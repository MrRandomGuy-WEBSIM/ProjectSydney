(() => {
  "use strict";

  const REPOSITORY = "MrRandomGuy-WEBSIM/ProjectSydney";
  const V86_BUILD_BASE = "https://cdn.jsdelivr.net/npm/v86@0.5.530/build/";
  const V86_BIOS_BASE = "https://raw.githubusercontent.com/copy/v86/master/bios/";
  const RELEASE_API = "https://api.github.com/repos/" + REPOSITORY + "/releases/tags/latest";

  const screen = document.getElementById("screen");
  const screenText = screen.querySelector(".v86-text-screen");
  const screenCanvas = screen.querySelector(".v86-graphical-screen");
  const statusDetail = document.getElementById("status-detail");
  const statusLight = document.getElementById("status-light");
  const startButton = document.getElementById("start-button");
  const pauseButton = document.getElementById("pause-button");
  const restartButton = document.getElementById("restart-button");

  let emulator = null;
  let running = false;
  let paused = false;
  let diskImages = null;
  let biosImages = null;
  let wasmBytes = null;
  let starting = false;

  function setStatus(message, ready = false) {
    statusDetail.textContent = message;
    statusLight.classList.toggle("ready", ready);
  }

  function formatBytes(bytes) {
    const units = ["B", "KB", "MB", "GB", "TB"];
    let value = Math.max(0, bytes);
    let unit = 0;
    while (value >= 1024 && unit < units.length - 1) {
      value /= 1024;
      unit += 1;
    }
    const decimals = unit === 0 ? 0 : 1;
    return value.toFixed(decimals) + " " + units[unit];
  }

  function setControls() {
    startButton.disabled = !diskImages || running || starting;
    pauseButton.disabled = !emulator || (!running && !paused);
    pauseButton.textContent = paused ? "Resume" : "Pause";
    restartButton.disabled = !diskImages || starting;
  }

  function showError(message) {
    starting = false;
    running = false;
    setStatus(message);
    const note = document.createElement("p");
    note.className = "error-note";
    note.textContent = message;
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
      throw new Error("Could not retrieve the latest release (HTTP " + response.status + ").");
    }

    const release = await response.json();
    const assets = release.assets || [];
    const iso = assets.find(asset => asset.name === "Windows96.iso");
    const disk = assets.find(asset => asset.name === "Windows96-data.img");

    if (!iso || !disk) {
      throw new Error("The latest release is missing Windows96.iso or Windows96-data.img.");
    }
    return { isoUrl: iso.browser_download_url, diskUrl: disk.browser_download_url };
  }

  async function loadBiosImages() {
    if (biosImages) return biosImages;

    async function loadOne(fileName, label) {
      setStatus("Downloading " + label + "…");
      const controller = new AbortController();
      const timeout = setTimeout(() => controller.abort(), 30000);
      try {
        const response = await fetch(V86_BIOS_BASE + fileName, {
          cache: "force-cache",
          signal: controller.signal
        });
        if (!response.ok) {
          throw new Error(label + " download returned HTTP " + response.status + ".");
        }
        const buffer = await response.arrayBuffer();
        if (!buffer.byteLength) {
          throw new Error(label + " download returned an empty file.");
        }
        return buffer;
      } catch (error) {
        if (error && error.name === "AbortError") {
          throw new Error(label + " download timed out after 30 seconds.");
        }
        throw error;
      } finally {
        clearTimeout(timeout);
      }
    }

    const vga = await loadOne("vgabios.bin", "VGA BIOS");
    const system = await loadOne("seabios.bin", "SeaBIOS");
    biosImages = { vga, system };
    return biosImages;
  }

  async function loadWasm() {
    if (wasmBytes) return wasmBytes;

    const sources = [
      "https://cdn.jsdelivr.net/npm/v86@0.5.530/build/v86.wasm",
      "https://unpkg.com/v86@0.5.530/build/v86.wasm"
    ];
    let lastError = null;

    for (let index = 0; index < sources.length; index += 1) {
      const source = sources[index];
      const sourceName = index === 0 ? "jsDelivr" : "unpkg";
      const controller = new AbortController();
      const timeout = setTimeout(() => controller.abort(), 25000);

      try {
        setStatus("Downloading v86.wasm from " + sourceName + "…");
        const response = await fetch(source, {
          cache: "no-store",
          signal: controller.signal
        });
        if (!response.ok) {
          throw new Error(sourceName + " returned HTTP " + response.status + ".");
        }

        const total = Number(response.headers.get("content-length")) || 0;
        const chunks = [];
        let loaded = 0;

        if (response.body && response.body.getReader) {
          const reader = response.body.getReader();
          while (true) {
            const result = await reader.read();
            if (result.done) break;
            chunks.push(result.value);
            loaded += result.value.byteLength;
            setStatus("Downloading v86.wasm from " + sourceName + " — " +
              (total > 0
                ? Math.round((loaded / total) * 100) + "% (" + formatBytes(loaded) + " / " + formatBytes(total) + ")"
                : formatBytes(loaded) + " received"));
          }
        } else {
          const buffer = await response.arrayBuffer();
          chunks.push(new Uint8Array(buffer));
          loaded = buffer.byteLength;
        }

        if (!loaded) throw new Error(sourceName + " returned an empty v86.wasm file.");
        const bytes = new Uint8Array(loaded);
        let offset = 0;
        for (const chunk of chunks) {
          bytes.set(chunk, offset);
          offset += chunk.byteLength;
        }
        wasmBytes = bytes.buffer;
        setStatus("Initialising v86.wasm (" + formatBytes(loaded) + ")…");
        return wasmBytes;
      } catch (error) {
        lastError = error;
        if (error && error.name === "AbortError") {
          lastError = new Error(sourceName + " timed out after 25 seconds.");
        }
        if (index + 1 < sources.length) {
          setStatus(sourceName + " stalled; trying the backup v86.wasm source…");
        }
      } finally {
        clearTimeout(timeout);
      }
    }

    throw new Error("Could not download v86.wasm from either source. " +
      (lastError && lastError.message ? lastError.message : "Check the network connection."));
  }

  async function startEmulator() {
    if (!diskImages || starting) return;
    const V86Constructor = window.V86 || window.V86Starter;
    if (typeof V86Constructor !== "function") {
      showError("The v86 JavaScript library did not load. The page could not find its V86 constructor.");
      return;
    }

    starting = true;
    setControls();
    screen.replaceChildren(screenText, screenCanvas);
    try {
      await loadBiosImages();
      await loadWasm();
    } catch (error) {
      showError("Could not load an emulator component: " + (error && error.message ? error.message : String(error)));
      return;
    }
    if (!starting) return;
    setStatus("Initialising the x86 emulator and disk images…");
    screenText.textContent = "";
    screenCanvas.style.display = "none";
    try {
      emulator = new V86Constructor({
        wasm_fn: async imports => {
          const result = await WebAssembly.instantiate(wasmBytes, imports);
          return result.instance.exports;
        },
        memory_size: 128 * 1024 * 1024,
        vga_memory_size: 8 * 1024 * 1024,
        screen_container: screen,
        bios: { buffer: biosImages.system },
        vga_bios: { buffer: biosImages.vga },
        cdrom: { url: diskImages.isoUrl },
        hda: { url: diskImages.diskUrl, async: true, size: 33554432 },
        boot_order: 0x213,
        autostart: true,
        disable_speaker: false
      });

      emulator.add_listener("download-progress", progress => {
        if (!starting || !progress) return;
        const name = progress.file_name || "emulator files";
        if (progress.lengthComputable && progress.total > 0) {
          const percent = Math.round((progress.loaded / progress.total) * 100);
          setStatus("Downloading " + name + " — " + percent + "% (" +
            formatBytes(progress.loaded) + " / " + formatBytes(progress.total) + ")");
        } else if (progress.loaded > 0) {
          setStatus("Downloading " + name + " — " + formatBytes(progress.loaded) + " received");
        } else {
          setStatus("Preparing " + name + "…");
        }
      });
      emulator.add_listener("download-error", error => {
        const name = error && error.file_name ? error.file_name : "a required emulator file";
        showError("Download failed: " + name + ". Check the connection and reload the page.");
      });

      emulator.add_listener("emulator-ready", () => {
        starting = false;
        running = true;
        paused = false;
        setStatus("Emulator ready — booting Project Sydney…", true);
        setControls();
      });
      emulator.add_listener("emulator-started", () => {
        starting = false;
        running = true;
        paused = false;
        setStatus("Project Sydney is running", true);
        setControls();
      });
      emulator.add_listener("emulator-stopped", () => {
        running = false;
        if (!paused) setStatus("The emulator stopped.");
        setControls();
      });
      setControls();
    } catch (error) {
      showError("Could not create the x86 emulator: " + (error && error.message ? error.message : String(error)));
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
    setStatus("Project Sydney is running", true);
    setControls();
  });

  pauseButton.addEventListener("click", () => {
    if (!emulator) return;
    if (paused) {
      emulator.run();
      running = true;
      paused = false;
      setStatus("Project Sydney is running", true);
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

  window.addEventListener("error", event => {
    if (event.target && event.target.tagName === "SCRIPT") {
      showError("The v86 library script could not be downloaded. Check CDN access and reload the page.");
    }
  }, true);

  window.addEventListener("unhandledrejection", event => {
    if (starting) {
      const reason = event.reason;
      showError("The x86 emulator failed to initialise: " +
        (reason && reason.message ? reason.message : String(reason)));
    }
  });

  (async () => {
    try {
      diskImages = await findLatestImages();
      setControls();
      startEmulator();
    } catch (error) {
      showError(error && error.message ? error.message : String(error));
    }
  })();
})();