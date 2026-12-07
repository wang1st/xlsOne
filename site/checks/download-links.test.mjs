import test from 'node:test';
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import vm from 'node:vm';

const html = readFileSync(new URL('../xlsone/download.html', import.meta.url), 'utf8');
const ids = ['dl-linux-arm64', 'dl-linux-amd64', 'dl-windows-msi', 'dl-windows', 'dl-macos'];
const script = [...html.matchAll(/<script>([\s\S]*?)<\/script>/g)].at(-1)[1];

function initialLinks() {
    return Object.fromEntries(ids.map(id => [id, {
        href: html.match(new RegExp(`<a id="${id}" href="([^"]+)"`))[1]
    }]));
}

test('all five Chinese downloads work as on-site links without JavaScript', () => {
    for (const link of Object.values(initialLinks())) {
        const url = new URL(link.href);
        assert.equal(url.origin, 'https://z-pulse.cn');
        assert.ok(url.pathname.startsWith('/downloads/'));
        assert.match(url.pathname, /1\.2\.0.*\.(?:msi|zip|dmg|deb)$/);
    }
    assert.match(html, /id="ver"[^>]*>v1\.2\.0<\/span>/);
});

test('a foreign update URL cannot replace any Chinese download button', async () => {
    const links = initialLinks();
    const before = structuredClone(links);
    links.ver = { textContent: 'v1.2.0' };
    const platforms = ['linux_arm64', 'linux_amd64', 'windows_amd64', 'windows_amd64_zip', 'macos'];
    const downloads = Object.fromEntries(platforms.map((platform, index) => [platform, links[ids[index]].href]));
    downloads.macos = 'https://github.com/example/releases/download/v2.0.0/app.dmg';
    vm.runInNewContext(script, {
        URL,
        document: { getElementById: id => links[id] },
        fetch: async () => ({ ok: true, json: async () => ({ latest_version: '2.0.0', downloads }) })
    });
    await new Promise(resolve => setImmediate(resolve));
    for (const id of ids) assert.equal(links[id].href, before[id].href);
    assert.equal(links.ver.textContent, 'v1.2.0');
});

test('a complete on-site update refreshes all five links and the version together', async () => {
    const links = initialLinks();
    links.ver = { textContent: 'v1.2.0' };
    const platforms = ['linux_arm64', 'linux_amd64', 'windows_amd64', 'windows_amd64_zip', 'macos'];
    const downloads = Object.fromEntries(platforms.map((platform, index) => [
        platform, links[ids[index]].href.replace('1.2.0', '2.0.0')
    ]));
    vm.runInNewContext(script, {
        URL,
        document: { getElementById: id => links[id] },
        fetch: async (url, options) => {
            assert.equal(url, '/api/version');
            assert.equal(options.cache, 'no-store');
            return { ok: true, json: async () => ({ latest_version: '2.0.0', downloads }) };
        }
    });
    await new Promise(resolve => setImmediate(resolve));
    for (const [index, id] of ids.entries()) assert.equal(links[id].href, downloads[platforms[index]]);
    assert.equal(links.ver.textContent, 'v2.0.0');
});
