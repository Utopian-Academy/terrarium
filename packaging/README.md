# Release packages

`tools/make_packages.sh linux|windows|macos BUILD OUT` puts the downloads
together from a finished build. The Plugins workflow runs it, installs the
result with the same installer people use, and tests what was installed.
Nothing is published by a push. When a run on `main` has passed, a person
starts the "Publish a release" workflow with that run's number and the tag. It
publishes those exact files, with [the page](release-page.md) as its text.

| Folder | Goes into |
| --- | --- |
| `linux/` | Terrarium-Plugins-Linux.zip |
| `windows/` | Terrarium-Plugins-Windows.zip |
| `windows-app/` | Terrarium-Windows.zip |
| `macos-plugins/` | Terrarium-Plugins-Mac-AU.zip, compiled on the user's Mac |
| `macos-app/` | Terrarium-Mac.zip, compiled on the user's Mac |
| `notices/` | the licences of everything inside the plugins |

macOS packages compile on the user's own computer because the project has no
Apple developer certificate; an app built elsewhere would be blocked.
