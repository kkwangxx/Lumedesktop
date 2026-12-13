import test from 'node:test';
import assert from 'node:assert/strict';
import fs from 'node:fs';

const version = '1.1.7';
const numericVersion = '1,1,7,0';
const read = relative => fs.readFileSync(new URL(`../../${relative}`, import.meta.url), 'utf8');

test('build and update policy identify the 1.1.7 release', () => {
  assert.equal(read('CMakeLists.txt').match(/project\(LumeNativeRebuild VERSION ([\d.]+)/)?.[1], version);
  assert.equal(read('core/application_settings/application_settings.h').match(/CurrentVersion\[\] = "([\d.]+)"/)?.[1], version);
});

test('Windows numeric and display resource versions match the new release', () => {
  const resource = read('platform/windows/lume_app.rc');
  assert.equal(resource.match(/FILEVERSION\s+([\d,]+)/)?.[1], numericVersion);
  assert.equal(resource.match(/PRODUCTVERSION\s+([\d,]+)/)?.[1], numericVersion);
  for (const field of ['FileVersion', 'ProductVersion']) {
    assert.equal(resource.match(new RegExp(`VALUE "${field}", "([\\d.]+)"`))?.[1], version);
  }
});
