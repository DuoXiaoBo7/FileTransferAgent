(() => {
  "use strict";

  const dropzone = document.getElementById("dropzone");
  const fileInput = document.getElementById("file-input");
  const queue = document.getElementById("queue");
  const queueList = document.getElementById("queue-list");
  const queueCount = document.getElementById("queue-count");
  const clearQueueBtn = document.getElementById("clear-queue");
  const uploadBtn = document.getElementById("upload-btn");
  const progressWrap = document.getElementById("progress-wrap");
  const progressBar = document.getElementById("progress-bar");
  const progressLabel = document.getElementById("progress-label");
  const resultBox = document.getElementById("result");
  const subjectOptions = document.getElementById("subject-options");

  const SUBJECTS = ["语文", "数学", "英语", "物理", "化学", "政治", "历史", "地理", "生物"];
  const SUBJECT_COOKIE = "fta_subject";

  let queued = [];
  let uploading = false;

  function getCookie(name) {
    for (const part of document.cookie.split(";")) {
      const idx = part.indexOf("=");
      if (idx < 0) continue;
      if (part.slice(0, idx).trim() === name) {
        return decodeURIComponent(part.slice(idx + 1).trim());
      }
    }
    return "";
  }

  function setCookie(name, value) {
    document.cookie = `${name}=${encodeURIComponent(value)}; path=/; max-age=31536000; SameSite=Lax`;
  }

  function selectedSubject() {
    const checked = subjectOptions.querySelector('input[name="subject"]:checked');
    return checked ? checked.value : SUBJECTS[0];
  }

  function initSubject() {
    const saved = getCookie(SUBJECT_COOKIE);
    const initial = SUBJECTS.includes(saved) ? saved : SUBJECTS[0];
    for (const radio of subjectOptions.querySelectorAll('input[name="subject"]')) {
      radio.checked = radio.value === initial;
    }
    setCookie(SUBJECT_COOKIE, initial);
  }

  function formatBytes(bytes) {
    if (bytes < 1024) return `${bytes} B`;
    if (bytes < 1024 * 1024) return `${(bytes / 1024).toFixed(1)} KiB`;
    return `${(bytes / (1024 * 1024)).toFixed(2)} MiB`;
  }

  function escapeHtml(text) {
    return String(text).replace(/[&<>"']/g, (ch) => ({
      "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;", "'": "&#39;"
    }[ch]));
  }

  function renderQueue() {
    queueCount.textContent = String(queued.length);
    queueList.replaceChildren();
    queued.forEach((file, index) => {
      const li = document.createElement("li");
      li.innerHTML =
        `<span class="queue-name" title="${escapeHtml(file.name)}">${escapeHtml(file.name)}</span>` +
        `<span class="queue-size">${formatBytes(file.size)}</span>` +
        `<button type="button" class="remove-btn" data-index="${index}" title="移除">&times;</button>`;
      li.querySelector(".remove-btn").addEventListener("click", () => {
        queued.splice(index, 1);
        renderQueue();
      });
      queueList.appendChild(li);
    });
    queue.hidden = queued.length === 0;
    uploadBtn.disabled = uploading || queued.length === 0;
  }

  function addFiles(fileList) {
    for (const file of Array.from(fileList)) {
      queued.push(file);
    }
    resultBox.hidden = true;
    renderQueue();
  }

  function showResult(text) {
    resultBox.textContent = text;
    resultBox.hidden = false;
  }

  function uploadFiles() {
    if (uploading || queued.length === 0) return;

    const subject = selectedSubject();
    setCookie(SUBJECT_COOKIE, subject);

    const files = queued.slice();
    const form = new FormData();
    form.append("subject", subject);
    files.forEach((file) => form.append("file", file, file.name));

    uploading = true;
    uploadBtn.disabled = true;
    progressWrap.hidden = false;
    progressBar.style.width = "0%";
    progressLabel.textContent = "0%";

    const xhr = new XMLHttpRequest();
    xhr.open("POST", "/api/upload", true);

    xhr.upload.onprogress = (event) => {
      if (!event.lengthComputable) return;
      const pct = Math.round((event.loaded / event.total) * 100);
      progressBar.style.width = `${pct}%`;
      progressLabel.textContent = `${pct}%`;
    };

    xhr.onload = () => {
      uploading = false;
      let data = null;
      try { data = JSON.parse(xhr.responseText); } catch (_) { /* ignore */ }
      if (xhr.status >= 200 && xhr.status < 300 && data && data.ok) {
        showResult(`传输成功：${data.count} 个文件`);
        queued = queued.filter((f) => !files.includes(f));
      } else {
        showResult(`传输失败 (HTTP ${xhr.status})`);
      }
      renderQueue();
    };

    xhr.onerror = () => {
      uploading = false;
      showResult("网络错误：无法连接到文件服务");
      renderQueue();
    };

    xhr.send(form);
  }

  dropzone.addEventListener("click", () => fileInput.click());
  dropzone.addEventListener("keydown", (e) => {
    if (e.key === "Enter" || e.key === " ") {
      e.preventDefault();
      fileInput.click();
    }
  });
  fileInput.addEventListener("change", () => {
    addFiles(fileInput.files);
    fileInput.value = "";
  });
  ["dragenter", "dragover"].forEach((type) => {
    dropzone.addEventListener(type, (e) => {
      e.preventDefault();
      dropzone.classList.add("dragover");
    });
  });
  ["dragleave", "drop"].forEach((type) => {
    dropzone.addEventListener(type, (e) => {
      e.preventDefault();
      dropzone.classList.remove("dragover");
    });
  });
  dropzone.addEventListener("drop", (e) => addFiles(e.dataTransfer.files));

  subjectOptions.addEventListener("change", (e) => {
    if (e.target && e.target.name === "subject") {
      setCookie(SUBJECT_COOKIE, e.target.value);
    }
  });

  clearQueueBtn.addEventListener("click", () => { queued = []; renderQueue(); });
  uploadBtn.addEventListener("click", uploadFiles);

  initSubject();
  renderQueue();
})();
