const charts = document.querySelectorAll('article a[href*="benchmark/images/"] > img')

if (charts.length && typeof HTMLDialogElement !== "undefined") {
    const ja = document.documentElement.lang === "ja"
    const dialog = document.createElement("dialog")
    dialog.className = "chart-zoom"
    const toolbar = document.createElement("div")
    const size = document.createElement("button")
    const close = document.createElement("button")
    close.textContent = ja ? "閉じる" : "Close"
    toolbar.append(size, close)
    const image = document.createElement("img")
    dialog.append(toolbar, image)
    document.body.append(dialog)

    function fit(enabled) {
        image.classList.toggle("fit", enabled)
        size.textContent = enabled
            ? (ja ? "原寸で表示" : "Actual size")
            : (ja ? "幅に合わせる" : "Fit to width")
        dialog.scrollTo(0, 0)
    }

    size.addEventListener("click", () => fit(!image.classList.contains("fit")))
    close.addEventListener("click", () => dialog.close())
    dialog.addEventListener("click", event => {
        if (event.target === dialog) dialog.close()
    })
    for (const chart of charts) {
        const link = chart.parentElement
        link.setAttribute("aria-haspopup", "dialog")
        link.addEventListener("click", event => {
            if (!chart.naturalWidth || event.ctrlKey || event.metaKey || event.shiftKey || event.altKey) return
            image.src = link.href
            image.alt = chart.alt
            dialog.setAttribute("aria-label", chart.alt)
            dialog.style.width = `${chart.naturalWidth}px`
            dialog.showModal()
            size.hidden = chart.naturalWidth <= dialog.clientWidth
            fit(true)
            event.preventDefault()
        })
    }
}
