/* ============================================================
   GHIDRA JOURNEY — Client-side App
   Hash router, markdown fetch/render, theme toggle
   ============================================================ */

(function () {
  "use strict";

  // --- Module registry ---
  const MODULES = [
    { id: "00", dir: "00-setup", title: "Setup & Orientation" },
    { id: "01", dir: "01-disassembly", title: "What Disassembly Is" },
    { id: "02", dir: "02-reconnaissance", title: "Reconnaissance" },
    { id: "03", dir: "03-first-contact", title: "First Contact" },
    { id: "04", dir: "04-reading-the-listing", title: "Reading the Listing" },
    { id: "05", dir: "05-data-types", title: "Data Types & Structs" },
    { id: "06", dir: "06-xrefs-and-graphs", title: "XREFs & Graphs" },
    { id: "07", dir: "07-the-decompiler", title: "The Decompiler" },
    {
      id: "08",
      dir: "08-compiler-fingerprints",
      title: "Compiler Fingerprints",
    },
    { id: "09", dir: "09-scripting", title: "Scripting" },
    { id: "10", dir: "10-headless", title: "Headless Mode" },
    { id: "11", dir: "11-diffing", title: "Diffing & Comparison" },
    { id: "12", dir: "12-anti-re", title: "Anti-RE" },
    { id: "13", dir: "13-algorithms", title: "Algorithms" },
    { id: "14", dir: "14-dynamic-analysis", title: "Dynamic Analysis" },
    { id: "15", dir: "15-capstone", title: "Capstone" },
    // The Rust track. It builds on Module 9.
    { id: "R1", dir: "R1-rust-runtime", title: "The Rust Runtime" },
    { id: "R2", dir: "R2-strings-and-slices", title: "Strings & Slices" },
    { id: "R3", dir: "R3-enums-and-errors", title: "Enums & Errors" },
    { id: "R4", dir: "R4-traits-and-generics", title: "Traits & Generics" },
    { id: "R5", dir: "R5-rust-capstone", title: "Rust Capstone" },
  ];

  // --- DOM refs ---
  const sidebar = document.getElementById("sidebar");
  const hamburger = document.getElementById("hamburger");
  const backdrop = document.getElementById("sidebar-backdrop");
  const navLinks = document.getElementById("nav-links");
  const landing = document.getElementById("landing-page");
  const moduleContent = document.getElementById("module-content");
  const moduleNav = document.getElementById("module-nav");
  const navPrev = document.getElementById("nav-prev");
  const navNext = document.getElementById("nav-next");
  const navPrevLabel = document.getElementById("nav-prev-label");
  const navNextLabel = document.getElementById("nav-next-label");
  const themeToggle = document.getElementById("theme-toggle");
  const hljsThemeLink = document.getElementById("hljs-theme");

  // --- Configure marked ---
  marked.setOptions({
    gfm: true,
    breaks: false,
  });

  // --- Cache for fetched markdown ---
  const cache = {};

  // The module the reader is looking at (null on the landing page). A slow
  // fetch checks this before rendering, so it can't overwrite a newer page.
  let currentModule = null;

  // --- Theme ---
  function getStoredTheme() {
    return localStorage.getItem("ghidra-journey-theme") || "dark";
  }

  function applyTheme(theme) {
    document.documentElement.setAttribute("data-theme", theme);
    // Switch highlight.js CSS
    hljsThemeLink.href =
      theme === "dark"
        ? "vendor/highlight-dark.css"
        : "vendor/highlight-light.css";
    localStorage.setItem("ghidra-journey-theme", theme);
  }

  function toggleTheme() {
    document.body.classList.add("theme-transitioning");
    const current = document.documentElement.getAttribute("data-theme");
    applyTheme(current === "dark" ? "light" : "dark");
    setTimeout(
      () => document.body.classList.remove("theme-transitioning"),
      350,
    );
  }

  // Init theme
  applyTheme(getStoredTheme());
  themeToggle.addEventListener("click", toggleTheme);

  // --- Mobile sidebar ---
  function openSidebar() {
    sidebar.classList.add("open");
    hamburger.classList.add("open");
    backdrop.classList.add("visible");
    document.body.style.overflow = "hidden";
  }

  function closeSidebar() {
    sidebar.classList.remove("open");
    hamburger.classList.remove("open");
    backdrop.classList.remove("visible");
    document.body.style.overflow = "";
  }

  hamburger.addEventListener("click", function () {
    if (sidebar.classList.contains("open")) {
      closeSidebar();
    } else {
      openSidebar();
    }
  });

  backdrop.addEventListener("click", closeSidebar);

  // --- Active nav link ---
  function setActiveNav(moduleId) {
    navLinks.querySelectorAll("a").forEach(function (a) {
      a.classList.remove("active");
      if (moduleId === null && a.getAttribute("data-module") === "landing") {
        a.classList.add("active");
      } else if (a.getAttribute("data-module") === moduleId) {
        a.classList.add("active");
      }
    });
  }

  // --- Prev/Next navigation ---
  function updatePrevNext(moduleIndex) {
    if (moduleIndex < 0) {
      moduleNav.style.display = "none";
      return;
    }
    moduleNav.style.display = "flex";

    if (moduleIndex > 0) {
      const prev = MODULES[moduleIndex - 1];
      navPrev.href = "#module-" + prev.id;
      navPrevLabel.textContent = prev.id + " " + prev.title;
      navPrev.classList.remove("hidden");
    } else {
      navPrev.classList.add("hidden");
    }

    if (moduleIndex < MODULES.length - 1) {
      const next = MODULES[moduleIndex + 1];
      navNext.href = "#module-" + next.id;
      navNextLabel.textContent = next.id + " " + next.title;
      navNext.classList.remove("hidden");
    } else {
      navNext.classList.add("hidden");
    }
  }

  // --- Fetch and render module ---
  function showLanding() {
    currentModule = null;
    landing.style.display = "";
    moduleContent.style.display = "none";
    moduleNav.style.display = "none";
    setActiveNav(null);
    document.title = "Ghidra Journey \u2014 Reverse Engineering Learning Guide";
  }

  function showModule(moduleId) {
    var idx = MODULES.findIndex(function (m) {
      return m.id === moduleId;
    });
    if (idx === -1) {
      showLanding();
      return;
    }

    var mod = MODULES[idx];
    currentModule = moduleId;
    landing.style.display = "none";
    moduleContent.style.display = "";
    setActiveNav(moduleId);
    updatePrevNext(idx);

    document.title =
      "Module " + mod.id + ": " + mod.title + " \u2014 Ghidra Journey";

    // Check cache
    if (cache[moduleId]) {
      renderMarkdown(cache[moduleId]);
      return;
    }

    // Show loading
    moduleContent.innerHTML =
      '<div class="loading-indicator">Loading module\u2026</div>';

    // When served from site/ subdir (local dev), go up one level.
    // On GitHub Pages (root), modules/ is a sibling to index.html.
    var modulesBase = window.location.pathname.includes("/site/")
      ? "../modules/"
      : "modules/";
    var url = modulesBase + mod.dir + "/README.md";
    fetch(url)
      .then(function (res) {
        if (!res.ok) throw new Error("HTTP " + res.status);
        return res.text();
      })
      .then(function (md) {
        cache[moduleId] = md;
        if (currentModule === moduleId) renderMarkdown(md);
      })
      .catch(function (err) {
        if (currentModule !== moduleId) return;
        moduleContent.innerHTML =
          '<div class="error-message">Failed to load module: ' +
          err.message +
          "<br>Make sure you're serving from the project root:<br><code>python3 -m http.server 8000</code></div>";
      });
  }

  function renderMarkdown(md) {
    moduleContent.innerHTML = marked.parse(md);

    // Highlight all code blocks
    moduleContent.querySelectorAll("pre code").forEach(function (block) {
      hljs.highlightElement(block);
    });

    // Wrap tables in a scrollable container
    moduleContent.querySelectorAll("table").forEach(function (table) {
      if (!table.parentElement.classList.contains("table-wrap")) {
        var wrapper = document.createElement("div");
        wrapper.className = "table-wrap";
        wrapper.style.overflowX = "auto";
        table.parentNode.insertBefore(wrapper, table);
        wrapper.appendChild(table);
      }
    });

    // Links between modules point to README files, so that they work on
    // GitHub. Here, send them to the module's page instead.
    moduleContent.querySelectorAll('a[href^="../"]').forEach(function (link) {
      var dir = link.getAttribute("href").split("/")[1];
      var target = MODULES.find(function (m) {
        return m.dir === dir;
      });
      if (target) link.setAttribute("href", "#module-" + target.id);
    });

    // Scroll to top
    window.scrollTo({ top: 0, behavior: "smooth" });
  }

  // --- Router ---
  function route() {
    var hash = window.location.hash;

    if (!hash || hash === "#" || hash === "#landing") {
      showLanding();
      return;
    }

    // Parse #module-XX, or #module-RX for the Rust track
    var match = hash.match(/^#module-(\d{2}|R\d)$/);
    if (match) {
      showModule(match[1]);
    } else {
      showLanding();
    }

    // Close sidebar on mobile after nav
    closeSidebar();
  }

  // Listen for hash changes
  window.addEventListener("hashchange", route);

  // Handle nav link clicks for smooth mobile experience
  navLinks.addEventListener("click", function (e) {
    var link = e.target.closest("a");
    if (link && window.innerWidth <= 900) {
      // Small delay to let hash update before closing
      setTimeout(closeSidebar, 100);
    }
  });

  // Landing page card/CTA clicks
  landing.addEventListener("click", function (e) {
    var link = e.target.closest('a[href^="#module-"]');
    if (link) {
      // Hash will change, triggering route()
    }
  });

  // Initial route
  route();
})();
