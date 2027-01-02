// A cloud of points, and four short rules.
const on = { breathe: true, turn: false, fringe: false, hand: true };
const cells = [];

function setup() {
  createCanvas(windowWidth, windowHeight);
  strokeCap(ROUND);
  for (let i = 0; i < 3600; i++) {
    const a = random(TAU);
    const rim = i % 6 === 0;
    const d = rim ? random(0.97, 1.08) : sqrt(random()) * 0.97;
    const blue = random(['#4d5d6b', '#6d7f8c', '#93a3ad']);
    cells.push({
      x: cos(a) * d, y: sin(a) * d, d, size: random(1.5, 4),
      colour: color(d < 0.24 ? '#dc9540' : rim ? '#c3d3dc' : blue),
    });
  }
}

function draw() {
  background(0);
  translate(width / 2, height / 2);
  const s = min(width, height) * 0.36;
  const t = millis() / 1000;
  const hand = { x: (mouseX - width / 2) / s, y: (mouseY - height / 2) / s };

  for (const c of cells) {
    let { x, y } = c;
    if (on.breathe) {
      const k = 1 + sin(t * 1.3) * 0.07 * c.d * (0.7 + 0.3 * sin(c.x * 3 + c.y * 2));
      x *= k;
      y *= k;
    }
    if (on.turn) {
      const a = sin(t * 0.3) * 2.2 * max(0.85 - c.d, 0);
      [x, y] = [x * cos(a) - y * sin(a), x * sin(a) + y * cos(a)];
    }
    if (on.fringe && c.d > 0.95) {
      const k = 1 + max(sin((c.x + c.y) * 9 - t * 5), 0) * 0.1;
      x *= k;
      y *= k;
    }
    if (on.hand) {
      const d = max(dist(x, y, hand.x, hand.y), 0.001);
      const push = 0.3 * exp(-5 * d * d);
      x += (x - hand.x) / d * push;
      y += (y - hand.y) / d * push;
    }
    stroke(c.colour);
    strokeWeight(c.size);
    point(x * s, y * s);
  }
}

function windowResized() {
  resizeCanvas(windowWidth, windowHeight);
}
