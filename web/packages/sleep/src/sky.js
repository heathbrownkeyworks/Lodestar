// The day as the wait menu's designs draw it: the hour of the day read from what the game sends, the parts
// of the day, the colour of the sky at each hour, and when a wait of so many hours ends.

// The parts of the day, each from its hour to the next one's.
export const PHASES = [
  { id: 'dawn', name: 'Dawn', at: 5 },
  { id: 'morning', name: 'Morning', at: 8 },
  { id: 'afternoon', name: 'Afternoon', at: 12 },
  { id: 'evening', name: 'Evening', at: 18 },
  { id: 'night', name: 'Night', at: 21 },
];

const counted = (value) => typeof value === 'number' && isFinite(value);
const wrap = (hour) => ((hour % 24) + 24) % 24;

// The hour of the day, 0 up to 24, and whether the game writes its clock in halves of the day ("9:42 AM"):
// the hour as the game sends it, or else read out of the game's own text. Null when neither says.
export function clockOf(state) {
  const found = /(\d{1,2}):(\d\d)(?:\s*([ap])\.?m\b)?/i.exec(typeof state?.time === 'string' ? state.time : '');
  const halves = found ? !!found[3] : true;
  let read = null;
  if (found) {
    const hour = Number(found[1]);
    const minute = Number(found[2]);
    const fits = minute < 60 && (halves ? hour >= 1 && hour <= 12 : hour < 24);
    if (fits) read = (halves ? (hour % 12) + (/p/i.test(found[3]) ? 12 : 0) : hour) + minute / 60;
  }
  const hour = counted(state?.hour) ? wrap(state.hour) : read;
  return hour === null ? null : { hour, halves };
}

export const dark = (hour) => hour < 6 || hour >= 20;

// An hour of the day as the game writes one.
export function written(hour, halves) {
  const minutes = Math.round(wrap(hour) * 60) % 1440;
  const whole = Math.floor(minutes / 60);
  const face = `${halves ? whole % 12 || 12 : String(whole).padStart(2, '0')}:${minutes % 60 < 10 ? '0' : ''}${minutes % 60}`;
  return halves ? `${face} ${whole < 12 ? 'AM' : 'PM'}` : face;
}

// A round hour of the day, short, for a dial or a scale: "6 AM", "Noon", "18".
export function hourMark(hour, halves) {
  const whole = wrap(Math.round(hour));
  if (!halves) return String(whole).padStart(2, '0');
  if (whole === 0) return 'Midnight';
  if (whole === 12) return 'Noon';
  return `${whole % 12} ${whole < 12 ? 'AM' : 'PM'}`;
}

export function phaseAt(hour) {
  const h = wrap(hour);
  let found = PHASES[PHASES.length - 1];
  for (const phase of PHASES) if (h >= phase.at) found = phase;
  return found;
}

// The sky's colour at an hour of the day, between these.
const SKY = [
  [0, [26, 34, 66]],
  [4, [34, 40, 80]],
  [5, [104, 72, 104]],
  [6, [190, 116, 96]],
  [7.5, [226, 170, 116]],
  [10, [236, 210, 156]],
  [13, [244, 226, 176]],
  [16, [236, 198, 130]],
  [18, [216, 132, 90]],
  [19.5, [146, 84, 126]],
  [21, [58, 56, 104]],
  [24, [26, 34, 66]],
];

export function skyRgb(hour) {
  const h = wrap(hour);
  for (let i = 1; i < SKY.length; i++) {
    const [b, to] = SKY[i];
    if (h <= b) {
      const [a, from] = SKY[i - 1];
      const t = (h - a) / (b - a);
      return from.map((value, k) => Math.round(value + (to[k] - value) * t));
    }
  }
  return SKY[0][1];
}

export const skyAt = (hour, alpha = 1) => `rgba(${skyRgb(hour).join(', ')}, ${alpha})`;

// A linear gradient of the sky over the hours from `from` for `span` hours.
export function skyGradient(from, span, direction = '90deg') {
  const stops = [];
  const parts = Math.max(8, Math.round(span * 2));
  for (let i = 0; i <= parts; i++) stops.push(`${skyAt(from + (span * i) / parts)} ${((i / parts) * 100).toFixed(2)}%`);
  return `linear-gradient(${direction}, ${stops.join(', ')})`;
}

// When a wait of `count` hours from `now` ends: the hour, how many days on, in words, and its part of the day.
export function endAt(now, count) {
  if (!now) return null;
  const minutes = Math.round((now.hour + count) * 60);
  const days = Math.floor(minutes / 1440);
  const hour = (minutes % 1440) / 60;
  return {
    hour,
    days,
    clock: written(hour, now.halves),
    day: days === 1 ? 'tomorrow' : days > 1 ? `in ${days} days` : '',
    dark: dark(hour),
    phase: phaseAt(hour),
  };
}

// The fewest whole hours from now that reach a part of the day: 1 to 24.
export function reach(now, phase) {
  if (!now) return null;
  return Math.ceil(wrap(phase.at - now.hour) - 1e-9) || 24;
}

// The next (dir 1) or the last (dir -1) count of hours that reaches a part of the day, from `hours`, within
// 1 and `top`. The count itself when there is none.
export function beat(now, hours, dir, top) {
  if (!now) return hours;
  const all = [];
  for (const phase of PHASES) for (let at = reach(now, phase); at <= top; at += 24) all.push(at);
  all.sort((a, b) => a - b);
  if (dir > 0) return all.find((at) => at > hours) ?? hours;
  return all.findLast((at) => at < hours) ?? 1;
}
