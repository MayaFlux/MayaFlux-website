"""Exercise the deployment notification flow without network access."""

import json
from pathlib import Path
from tempfile import TemporaryDirectory
from unittest import TestCase, main
from unittest.mock import patch

import indexnow


def sitemap(entries):
    return ('<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">' + ''.join(
        f'<url><loc>{indexnow.ORIGIN}/{route}/</loc><lastmod>{modified}</lastmod></url>'
        for route, modified in entries.items()
    ) + '</urlset>').encode()


class IndexNowTest(TestCase):
    def test_batch_excludes_unchanged_pages_and_waits_for_deployment(self):
        old = sitemap({'updated': '2026-12-01', 'same': '2026-12-01', 'removed': '2026-12-01'})
        new = sitemap({'updated': '2026-12-14', 'same': '2026-12-01', 'added': '2026-12-14'})
        key = 'example-test-key'
        with TemporaryDirectory() as temporary, patch.dict('os.environ', {'INDEXNOW_KEY': key, 'GITHUB_OUTPUT': ''}):
            dist = Path(temporary)
            batch = dist / 'batch.json'
            (dist / 'sitemap.xml').write_bytes(new)
            with patch.object(indexnow, 'fetch', return_value=(200, old)) as fetch:
                indexnow.prepare(dist, batch)
                fetch.assert_called_once_with(indexnow.SITEMAP)
            urls = [f'{indexnow.ORIGIN}/{path}/' for path in ('added', 'removed', 'updated')]
            self.assertEqual(json.loads(batch.read_text())['urls'], urls)
            self.assertNotIn(key, batch.read_text())
            self.assertEqual((dist / f'{key}.txt').read_text().strip(), key)

            with patch.object(indexnow, 'fetch', side_effect=[(200, old), (200, new), (200, key.encode()), (202, b'')]) as fetch:
                with patch.object(indexnow.time, 'sleep'):
                    indexnow.notify(batch)
                self.assertEqual(fetch.call_count, 4)
                self.assertEqual(fetch.call_args_list[2].args, (f'{indexnow.ORIGIN}/{key}.txt',))
                endpoint, payload = fetch.call_args.args
                self.assertEqual(endpoint, indexnow.INDEXNOW)
                self.assertEqual(json.loads(payload), {'host': 'mayaflux.org', 'key': key, 'urlList': urls})

    def test_skips_batch_for_an_unchanged_sitemap(self):
        unchanged = sitemap({'same': '2026-12-01'})
        with TemporaryDirectory() as temporary, patch.dict('os.environ', {'INDEXNOW_KEY': 'example-test-key'}):
            dist = Path(temporary)
            batch = dist / 'batch.json'
            (dist / 'sitemap.xml').write_bytes(unchanged)
            with patch.object(indexnow, 'fetch', return_value=(200, unchanged)):
                indexnow.prepare(dist, batch)
            self.assertFalse(batch.exists())

    def test_manual_batch_includes_all_canonical_urls(self):
        current = sitemap({'words': '2026-12-14', 'grains': '2026-12-01'})
        with TemporaryDirectory() as temporary:
            dist = Path(temporary)
            batch = dist / 'batch.json'
            output = dist / 'output'
            (dist / 'sitemap.xml').write_bytes(current)
            with patch.dict('os.environ', {'INDEXNOW_KEY': 'example-test-key', 'GITHUB_OUTPUT': str(output)}):
                with patch.object(indexnow, 'fetch') as fetch:
                    indexnow.prepare(dist, batch, all_urls=True)
                    fetch.assert_not_called()
            self.assertEqual(json.loads(batch.read_text())['urls'], [
                f'{indexnow.ORIGIN}/grains/', f'{indexnow.ORIGIN}/words/',
            ])
            self.assertEqual(output.read_text(), 'has_batch=true\n')

    def test_rejects_other_origins(self):
        invalid = sitemap({'same': '2026-12-01'}).replace(b'mayaflux.org', b'example.net')
        with self.assertRaisesRegex(ValueError, 'canonical URL'):
            indexnow.sitemap_entries(invalid)


if __name__ == '__main__':
    main()
