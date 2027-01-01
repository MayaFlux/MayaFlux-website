// Draw a stroke, and it is made of that stroke.
const on = { itself: true, turned: true, hurry: true };
let mark = [];

function setup() {
  createCanvas(windowWidth, windowHeight);
  strokeCap(ROUND);
  for (let i = 0; i <= 60; i++) {
    const a = PI + (i / 60) * 4.2;
    mark.push({ x: width / 2 + cos(a) * height * 0.24, y: height * 0.46 + sin(a) * height * 0.3 * (1 - i / 120), w: 16 * sin(PI * i / 60) + 2 });
  }
}

function draw() {
  background('#e9e5d9');
  if (!on.itself || mouseIsPressed || mark.length < 8) return line_(mark, '#1a1c22', 1);

  const xs = mark.map((p) => p.x), ys = mark.map((p) => p.y);
  const cx = (min(xs) + max(xs)) / 2, cy = (min(ys) + max(ys)) / 2;
  for (let n = 0; n < 70; n++) {
    const i = floor(map(n, 0, 69, 1, mark.length - 2));
    const p = mark[i], q = mark[i + 1];
    push();
    translate(p.x, p.y);
    if (on.turned) rotate(atan2(q.y - p.y, q.x - p.x) + HALF_PI);
    scale(0.05 + p.w * 0.008);
    translate(-cx, -cy);
    line_(mark, n === 30 ? '#c8321e' : '#1a1c22', 2);
    pop();
  }
}

function line_(points, ink, thick) {
  stroke(ink);
  for (let i = 1; i < points.length; i++) {
    const a = points[i - 1], b = points[i];
    strokeWeight((on.hurry ? b.w : 9) * thick);
    line(a.x, a.y, b.x, b.y);
  }
}

function mousePressed() {
  mark = [];
}

function mouseDragged() {
  const before = mark.at(-1);
  const quick = dist(mouseX, mouseY, pmouseX, pmouseY);
  const w = constrain(map(quick, 2, 50, 24, 3), 3, 24);
  mark.push({ x: mouseX, y: mouseY, w: before ? lerp(before.w, w, 0.3) : 3 });
  return false;
}

function windowResized() {
  resizeCanvas(windowWidth, windowHeight);
}
