# Working in PaulXStretch

- Keep investigations focused. Read only the code needed to diagnose or implement the request, and keep command output short.
- The user handles Windows builds with the **Build PaulXStretch** VS Code button and checks behavior by opening `PaulXStretch-Windows-x64/PaulXStretch.exe`. Run builds or launch the app only when the user requests it.
- Keep any other verification brief. Skip temporary test harnesses, repeated source inspections, and supplemental checks by default. If a specific regression warrants more, explain what needs checking.
