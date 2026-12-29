import { defineConfig, devices } from '@playwright/test';

const port = 5190;

// The kit's tests, against its demo page, which loads the built files as another mod's page would. The server
// serves this folder: the demo at /demo/index.html, the build at /dist/lodestar-kit/. It builds first and is
// never reused, so a server left running from an older build cannot answer for this one. The game draws with
// Ultralight, which is WebKit, so every test runs in WebKit as well as Chromium.
export default defineConfig({
  testDir: 'tests',
  fullyParallel: true,
  reporter: [['list']],
  use: { baseURL: `http://localhost:${port}` },
  webServer: {
    command: `npm run build && npx vite --port ${port} --strictPort`,
    url: `http://localhost:${port}/demo/index.html`,
    reuseExistingServer: false,
    timeout: 120000,
  },
  projects: [
    { name: 'chromium', use: { ...devices['Desktop Chrome'], viewport: { width: 1920, height: 1080 } } },
    // One pixel to a pixel, as the game draws: Desktop Safari's own setting is two.
    { name: 'webkit', use: { ...devices['Desktop Safari'], viewport: { width: 1920, height: 1080 }, deviceScaleFactor: 1 } },
  ],
});
