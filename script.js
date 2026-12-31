(() => {
  "use strict";

  const ISO_URL = "./Windows96.iso";
  const DISK_URL = "./Windows96-data.img";
  const V86_BASE = "https://copy.sh/v86/";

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

  function setStatus(message, ready = false) {
    status.textContent = message;
    statusDetail.textContent = message;
    statusLight.classList.toggle("ready", ready);
  }

  function setControls() {
    startButton.disabled = !emulator || running;
    pauseButton.disabled = !emulator || !running;
    pauseButton.textContent = paused ? "Resume" : "Pause";
    restartButton.disabled = !emulator;
  }

  function showError(message) {
    setStatus(message);
    const note = document.createElement("p");
    note.className = "error-note";
    note.textContent = "Check that Windows96.iso and Windows96-data.img are in the same folder as index.html, and open this page through a local web server.";
    screen.replaceChildren(note);
  }

  function createEmulator() {
    if (typeof V86Starter === "undefined") {
      showError("The v86 emulator library could not be loaded.");
      return;
    }

    setStatus("Loading ISO and disk image…");
    screen.innerHTML = "";

    try {
      emulator = new V86Starter({
        wasm_path: V86_BASE + "build/v86.wasm",
        memory_size: 128 * 1024 * 1024,
        vga_memory_size: 8 * 1024 * 1024,
        screen_container: screen,
        bios: { url: V86_BASE + "bios/seabios.bin" },
        vga_bios: { url: V86_BASE + "bios/vgabios.bin" },
        cdrom: { url: ISO_URL },
        hda: { url: DISK_URL },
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

      emulator.add_listener("download-progress", (event) => {
        if (event && event.loaded && event.total) {
          const percent = Math.round(event.loaded / event.total * 100);
          setStatus("Loading virtual machine files… " + percent + "%");
        }
      });

      emulator.add_listener("emulator-started", () => {
        running = true;
        paused = false;
        setStatus("Windows 96 is running", true);
        setControls();
      });

      emulator.add_listener("emulator-stopped", () => {
        running = false;
        paused = false;
        setStatus("Emulator stopped");
        setControls();
      });

      setControls();
    } catch (error) {
      showError("Could not start the emulator: " + error.message);
    }
  }

  startButton.addEventListener("click", () => {
    if (!emulator) {
      createEmulator();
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
      emulator.stop();
      running = false;
      paused = true;
      setStatus("Emulator paused");
    }
    setControls();
  });

  restartButton.addEventListener("click", () => {
    if (emulator) emulator.destroy();
    emulator = null;
    running = false;
    paused = false;
    setControls();
    createEmulator();
  });

  createEmulator();
})();
