import { expect, test } from '@playwright/test';

test.beforeEach(async ({ page, baseURL }) => {
  await page.route('**/*', (route) =>
    new URL(route.request().url()).origin === baseURL ? route.continue() : route.abort());
});

test('download cards keep installer links and nested controls independent', async ({ page }) => {
  await page.goto('/download/#download-weave-05');
  const mac = page.getByRole('button', { name: 'macOS', exact: true });
  const linux = page.getByRole('button', { name: 'Linux', exact: true });
  await mac.focus();
  await page.keyboard.press('Enter');
  await expect(mac).toHaveAttribute('aria-expanded', 'true');
  const warning = page.getByText('Why does macOS show this warning?', { exact: true });
  await warning.click();
  await expect(warning.locator('..')).toHaveAttribute('open', '');
  await expect(mac).toHaveAttribute('aria-expanded', 'true');

  const installer = page.getByRole('link', { name: /Download Weave .* for Linux/ });
  await expect(installer).toHaveAttribute('href', /Weave-linux\.AppImage$/);
  await installer.evaluate((link) => {
    link.addEventListener('click', (event) => event.preventDefault(), { once: true });
  });
  await installer.click();
  await expect(linux).toHaveAttribute('aria-expanded', 'false');
  await expect(mac).toHaveAttribute('aria-expanded', 'true');
  await page.locator('#weave-linux-details').locator('..').getByRole('heading', { name: 'Linux' }).click();
  await expect(linux).toHaveAttribute('aria-expanded', 'true');
  await expect(mac).toHaveAttribute('aria-expanded', 'false');
});

test('poster examples open by keyboard and provide copy feedback', async ({ page, context }) => {
  await context.grantPermissions(['clipboard-read', 'clipboard-write']);
  await page.goto('/posters/cpponline-2026/');
  const example = page.getByRole('button', { name: 'Example 1: Bouncing Bell', exact: true });
  await example.focus();
  await page.keyboard.press('Space');
  await expect(example).toHaveAttribute('aria-expanded', 'true');
  const panel = page.locator('#poster-example-1');
  const copy = panel.getByRole('button', { name: 'copy', exact: true }).first();
  await copy.focus();
  await page.keyboard.press('Enter');
  await expect(panel.getByRole('button', { name: 'copied', exact: true })).toBeVisible();
  expect(await page.evaluate(() => navigator.clipboard.readText())).toContain('void bouncing_bell()');
  const second = page.getByRole('button', { name: 'Example 1.2: Bouncing Bell Extended', exact: true });
  await second.click();
  await expect(second).toHaveAttribute('aria-expanded', 'true');
  await expect(example).toHaveAttribute('aria-expanded', 'false');
});

test('article fragments reopen lessons and remain below the sticky navigation', async ({ page }) => {
  const route = '/tutorials/sculpting-data/processing_expression/';
  const anchor = 'the-simplest-path-2';
  await page.goto(route);
  const target = page.locator(`#${anchor}`);
  await target.evaluate((heading) => { heading.closest('details.tutorial-lesson').open = false; });
  await expect(target).toBeHidden();
  await page.goto(`${route}#${anchor}`);
  await expect(target).toBeVisible();
  await expect.poll(() => target.evaluate((heading) =>
    heading.getBoundingClientRect().top >= document.querySelector('.navbar').getBoundingClientRect().bottom,
  )).toBe(true);
});

test('the opening of Foundations shows one thing at a time and leads to its lessons', async ({ page }) => {
  const route = '/tutorials/sculpting-data/foundations/';
  await page.goto('/tutorials/sculpting-data/foundations/01-bring-it-in/');
  await expect(page).toHaveURL(new RegExp(`${route}$`));
  await expect(page.locator('.door:visible')).toHaveAttribute('id', 'sound');
  const further = page.locator('#sound .door__on a');
  await expect(further).toHaveCount(2);
  await expect(further.first()).toHaveAttribute('href', `${route}02-sampling-and-taps/`);
  const explained = page.locator('#sound .explained');
  await expect(explained.locator('details[open]')).toHaveCount(0);
  const piece = explained.locator('nav a').nth(1);
  await piece.click();
  await expect(explained.locator('details[open]')).toHaveAttribute('id', 'sound-buffers');
  await piece.click();
  await expect(explained.locator('details[open]')).toHaveCount(0);
  await page.getByRole('tab', { name: 'an Alembic' }).click();
  await expect(page.locator('.door:visible')).toHaveAttribute('id', 'alembic');
  // A link to what stands behind a door opens the door.
  await page.goto('/');
  await page.goto(`${route}#behind-camera`);
  await expect(page.locator('.door:visible')).toHaveAttribute('id', 'film');
  await expect(page.locator('#behind-camera')).toHaveAttribute('open', '');
});

test('release notes collapse commit history and keep its deep link usable', async ({ page }) => {
  const release = '/releases/release/060/';
  await page.goto('/releases/');
  await expect(page.getByRole('link', { name: 'Upgrading from 0.5' })).toHaveAttribute('href', `${release}#upgrading-from-05`);
  await page.getByRole('link', { name: 'Read release notes' }).click();
  const inline = page.locator('code.astro-code').filter({ hasText: 'Facet<T>' }).first();
  await expect(inline.locator('span[style*="color"]').first()).toBeVisible();
  await expect(inline).not.toHaveAttribute('tabindex');
  const history = page.locator('details.release-history');
  const summary = history.locator('summary');
  const commits = history.locator('pre');
  await expect(commits).toBeHidden();
  await summary.focus();
  await page.keyboard.press('Space');
  await expect(commits).toBeVisible();
  await expect(commits).toContainText('7e8ca55b6f');
  await summary.click();
  await expect(commits).toBeHidden();
  await page.goto(`${release}#commit-summary`);
  await expect(commits).toBeVisible();
});

test('study programs open wide and dock the same source', async ({ page, context }) => {
  await context.grantPermissions(['clipboard-read', 'clipboard-write']);
  await page.setViewportSize({ width: 390, height: 844 });
  await page.goto('/personas/musician_starting/words/#words-drone');
  const program = page.locator('#words-drone-program');
  const toggle = program.locator('summary');
  const original = await program.locator('pre code').textContent();
  await expect(toggle).toHaveAttribute('aria-haspopup', 'dialog');
  await toggle.focus();
  await page.keyboard.press('Enter');
  const dialog = page.getByRole('dialog', { name: 'A drone with nothing struck' });
  await expect(dialog).toBeVisible();
  const code = dialog.locator('pre');
  await expect.poll(() => code.evaluate((pre) => pre.scrollWidth <= pre.clientWidth)).toBe(true);
  await dialog.getByRole('button', { name: 'copy', exact: true }).click();
  await expect(dialog.getByRole('button', { name: 'copied', exact: true })).toBeVisible();
  expect(await page.evaluate(() => navigator.clipboard.readText())).toEqual(original);
  await dialog.getByRole('button', { name: 'Dock on page' }).click();
  await expect(dialog).toBeHidden();
  await expect(program.locator('pre')).toBeVisible();
  const reopen = program.getByRole('button', { name: 'Open wide view' });
  await expect(reopen).toBeFocused();
  await reopen.click();
  await expect(dialog).toBeVisible();
  await page.keyboard.press('Escape');
  await expect(program.locator('pre')).toBeVisible();
  expect(await program.locator('pre code').textContent()).toEqual(original);
});

test('phone-width navigation exposes Knowledge and article References', async ({ page }) => {
  await page.setViewportSize({ width: 390, height: 844 });
  await page.goto('/tutorials/sculpting-data/temporal_plurality/08-raw-routines/');
  const menu = page.getByRole('navigation', { name: 'Main navigation' });
  const knowledge = menu.getByRole('link', { name: 'Knowledge' });
  await expect(knowledge).toBeInViewport();
  await page.getByRole('link', { name: 'References' }).click();
  await expect(page.locator('#workspace-selection')).toBeVisible();
  const relationship = page.getByRole('combobox', { name: 'Connection', exact: true });
  await expect(relationship).toHaveValue('references');
  await expect(page.getByRole('region', { name: 'Selected item and nearby connections' })).toBeVisible();
  await relationship.selectOption('reference');
  await page.getByRole('combobox', { name: 'Evidence type', exact: true }).selectOption('prose');
  const neighbor = page.locator('.workspace-connection').getByRole('link', { name: 'MayaFlux::schedule_metro', exact: true }).first();
  await neighbor.focus();
  await expect(page.locator('.react-flow__node.workspace-highlighted[data-id="symbol:MayaFlux::schedule_metro"]')).toBeVisible();
});
