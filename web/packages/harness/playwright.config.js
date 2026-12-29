import { defineConfig, devices } from '@playwright/test';

// HARNESS_PORT moves the dev server off 5180, so a second checkout's tests do not run against another's server.
const port = Number(process.env.HARNESS_PORT ?? 5180);

// The tests of the harness and of each menu in it. The game draws with Ultralight, which is WebKit, so every
// test runs in WebKit as well as Chromium.
export default defineConfig({
  testDir: 'tests',
  fullyParallel: true,
  reporter: [['list']],
  use: { baseURL: `http://localhost:${port}` },
  webServer: { command: `npx vite --port ${port}`, url: `http://localhost:${port}`, reuseExistingServer: true },
  projects: [
    { name: 'chromium', use: { ...devices['Desktop Chrome'], viewport: { width: 1920, height: 1080 } } },
    // One pixel to a pixel, as the game draws: Desktop Safari's own setting is two.
    { name: 'webkit', use: { ...devices['Desktop Safari'], viewport: { width: 1920, height: 1080 }, deviceScaleFactor: 1 } },
  ],
});
