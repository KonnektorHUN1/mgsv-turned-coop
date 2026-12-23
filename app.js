for (const b of document.querySelectorAll("[data-copy]")) {
  b.addEventListener("click", async () => {
    const said = document.querySelector("#copied");
    try {
      await navigator.clipboard.writeText(b.dataset.copy);
      said.textContent = `Copied ${b.dataset.copy}. Paste it into Discord's "Add friend".`;
    } catch {
      said.textContent = `Couldn't copy. The Discord name is ${b.dataset.copy}.`;
    }
  });
}
