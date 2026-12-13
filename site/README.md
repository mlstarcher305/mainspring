# Signalbox downloads page

A one-page site at https://signalbox.usekippy.com where friends download the newest Mac build and any
extension. It is plain static HTML with no build step: `index.html`, the icon and the favicons.

## Where the downloads come from

After every green push to `main`, the `publish` job in `.github/workflows/ci.yml` replaces the GitHub
pre-release tagged `latest-build` with that run's files:

- `Signalbox-macOS.zip`, the Mac build from the `app-macos` job;
- one zip per folder in `extensions/` that has a `signalbox-extension.json`, made by
  `tools/package-extensions.mjs` (tests left out). Each zip's label is
  `<name> <version> | <first sentence of the description>`.

The page reads that release from the GitHub API when it opens and lists what it finds, so a new extension
folder on `main` shows up on the page with no change here. If the API can't be reached, the page links to the
release instead. The page itself only changes when this folder does.

## Hosting

Cloudflare Pages, connected to this repository (where the other usekippy.com sites live): production branch
`main`, framework preset None, build command empty, build output directory `site`. The custom domain
`signalbox.usekippy.com` is set under the project's Custom domains tab, which also makes the DNS record.

Nothing in the page names its own address, so the domain can change in Cloudflare alone.
