// The kit's one script: importing it defines every ls-* element. Each wrapper adds its import here.
import { setArtBase } from '@lodestar/ui/paths';
import '../../../../data/Magelight/Lodestar/shared/tokens.css';
import './hosts.css';
import './Toggle.ce.svelte';
import './Slider.ce.svelte';
import './Row.ce.svelte';
import './Panel.ce.svelte';
import './Dialog.ce.svelte';
import './Tooltip.ce.svelte';
import './Field.ce.svelte';
import './Button.ce.svelte';
import './Choice.ce.svelte';
import './TextEntry.ce.svelte';
import './Title.ce.svelte';
import './TabBar.ce.svelte';
import './List.ce.svelte';
import './ScrollArea.ce.svelte';
import './Rule.ce.svelte';
import './Empty.ce.svelte';
import './Meter.ce.svelte';
import './Tag.ce.svelte';
import './HintBar.ce.svelte';
import './Hint.ce.svelte';
import './KeyCap.ce.svelte';
import './Icon.ce.svelte';
import './Segmented.ce.svelte';
import './Toast.ce.svelte';
import './Chip.ce.svelte';
import './Pips.ce.svelte';
import './RingGauge.ce.svelte';
import './ThemeSelect.ce.svelte';
import './theme.svelte.js';

// The art is beside this file, wherever the page that loads it is.
setArtBase(new URL(/* @vite-ignore */ './', import.meta.url).href);
