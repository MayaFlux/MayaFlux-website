"""Prepare a canonical URL diff before Pages deploys and notify IndexNow afterward."""

import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import time
from urllib.error import HTTPError, URLError
from urllib.parse import urlsplit
from urllib.request import Request, urlopen
from xml.etree import ElementTree


ORIGIN = 'https://mayaflux.org'
SITEMAP = ORIGIN + '/sitemap.xml'
INDEXNOW = 'https://api.indexnow.org/indexnow'
XMLNS = '{http://www.sitemaps.org/schemas/sitemap/0.9}'


def fetch(url, payload=None):
    headers = {'User-Agent': 'MayaFlux Pages deployment', 'Cache-Control': 'no-cache'}
    if payload is not None:
        headers['Content-Type'] = 'application/json; charset=utf-8'
    with urlopen(Request(url, data=payload, headers=headers), timeout=12) as response:
        return response.status, response.read()


def canonical(url):
    parts = urlsplit(url)
    return (parts.scheme == 'https' and parts.netloc == urlsplit(ORIGIN).netloc
            and parts.path.endswith('/') and not parts.query and not parts.fragment)


def sitemap_entries(data):
    root = ElementTree.fromstring(data)
    if root.tag != XMLNS + 'urlset':
        raise ValueError('Expected a sitemap URL set')
    entries = {}
    for entry in root.findall(XMLNS + 'url'):
        url = entry.findtext(XMLNS + 'loc')
        if not url or not canonical(url) or url in entries:
            raise ValueError('Unexpected or duplicate canonical URL in sitemap')
        entries[url] = entry.findtext(XMLNS + 'lastmod')
    return entries


def changed_urls(previous, current):
    return sorted(url for url in previous.keys() | current.keys()
                  if url not in previous or url not in current or previous[url] != current[url])


def configured_key():
    key = os.environ.get('INDEXNOW_KEY', '').strip()
    if key and not re.fullmatch(r'[A-Za-z0-9-]{8,128}', key):
        raise ValueError('INDEXNOW_KEY must be 8 to 128 letters, digits or hyphens')
    return key


def prepare(dist, batch, *, all_urls=False):
    key = configured_key()
    if not key:
        print('::warning::IndexNow is skipped until INDEXNOW_KEY is configured.')
        return

    sitemap = (dist / 'sitemap.xml').read_bytes()
    current = sitemap_entries(sitemap)
    if not current:
        raise ValueError('The build sitemap is empty')
    (dist / f'{key}.txt').write_text(key + '\n', encoding='utf-8')

    if all_urls:
        urls = sorted(current)
    else:
        try:
            _, previous_sitemap = fetch(SITEMAP)
        except HTTPError as error:
            if error.code != 404:
                raise
            previous = {}
        else:
            previous = sitemap_entries(previous_sitemap)
        urls = changed_urls(previous, current)
    if not urls:
        print('No canonical sitemap URLs changed.')
        return

    batch.write_text(json.dumps({'sitemap': sha256(sitemap).hexdigest(), 'urls': urls}) + '\n', encoding='utf-8')
    print(f'Prepared IndexNow notifications for {len(urls)} canonical URLs.')
    if output := os.environ.get('GITHUB_OUTPUT'):
        with Path(output).open('a', encoding='utf-8') as stream:
            stream.write('has_batch=true\n')


def wait_for_publish(expected_digest, key):
    for attempt in range(6):
        try:
            _, sitemap = fetch(f'{SITEMAP}?deploy={expected_digest[:12]}-{attempt}')
            if sha256(sitemap).hexdigest() == expected_digest:
                _, key_document = fetch(f'{ORIGIN}/{key}.txt')
                if key_document.decode('utf-8').strip() == key:
                    return
        except (HTTPError, URLError, TimeoutError):
            pass
        if attempt < 5:
            time.sleep(5)
    raise RuntimeError('The expected sitemap and IndexNow verification file are not live yet')


def notify(batch):
    key = configured_key()
    if not key:
        raise ValueError('INDEXNOW_KEY is missing')
    plan = json.loads(batch.read_text(encoding='utf-8'))
    urls = plan['urls']
    if not 0 < len(urls) <= 10_000 or not all(canonical(url) for url in urls):
        raise ValueError('Invalid canonical URL list in IndexNow batch')
    wait_for_publish(plan['sitemap'], key)
    payload = json.dumps({'host': urlsplit(ORIGIN).netloc, 'key': key, 'urlList': urls}).encode('utf-8')
    status, _ = fetch(INDEXNOW, payload)
    if status not in (200, 202):
        raise RuntimeError(f'Unexpected IndexNow response: {status}')
    print(f'IndexNow accepted {len(urls)} URLs (HTTP {status}).')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('step', choices=['prepare', 'notify'])
    parser.add_argument('--dist', type=Path, default=Path('dist'))
    parser.add_argument('--batch', type=Path, required=True)
    parser.add_argument('--all', dest='all_urls', action='store_true', help='prepare all canonical sitemap URLs')
    args = parser.parse_args()
    if args.step == 'prepare':
        prepare(args.dist, args.batch, all_urls=args.all_urls)
    else:
        notify(args.batch)
