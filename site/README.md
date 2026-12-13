# Signalbox website

The landing page served at https://signalbox.usekippy.com. It is plain static HTML with no build step:
`index.html`, images in `img/`, and the icons. Open `index.html` in a browser to preview it.

## Hosting

The site is a Cloudflare Pages project connected to this repository, which is where the other usekippy.com
sites live. Every push to `main` that touches `site/` deploys it; pull requests get preview URLs.

Pages settings: production branch `main`, framework preset None, build command empty, build output directory
`site`, build watch paths `site/*`. The custom domain `signalbox.usekippy.com` is added under the project's
Custom domains tab, which creates the DNS record in the usekippy.com zone.

## Changing the address

Pages and links use relative paths. The full address appears only in the `og:url` and `og:image` lines near
the top of `index.html`; change those two lines and the custom domain in Cloudflare.

## Screenshots

The pictures in `img/` are WebP copies of app screenshots. Replace them with newer ones of the same name when
the app changes; keep them under about 100 KB each.
