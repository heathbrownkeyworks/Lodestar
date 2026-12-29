import { defineConfig } from '@playwright/test';
import base from './playwright.config.js';

// npm run shots: a screenshot of every menu, scenario and screen size into shots/out, to be looked at.
// Narrow it with the environment: MENU=journal, SIZE=1080 (or 1440, wide), BACKDROP=snow.
export default defineConfig({ ...base, testDir: 'shots', testMatch: ['shots.js', 'themes.js'] });
