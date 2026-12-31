// Generates the Android project and applies the landscape + fullscreen settings.
import { execSync } from 'node:child_process';
import { existsSync, readFileSync, writeFileSync } from 'node:fs';

const run = (c) => execSync(c, { stdio: 'inherit' });
if (!existsSync('android')) run('npx cap add android');
run('npx cap sync android');

const patch = (file, find, repl) => {
  const s = readFileSync(file, 'utf8');
  if (s.includes(repl)) return;
  if (!s.includes(find)) throw new Error(`android-setup: "${find}" not found in ${file}`);
  writeFileSync(file, s.replace(find, repl));
};
patch('android/app/src/main/AndroidManifest.xml', '<activity', '<activity android:screenOrientation="sensorLandscape"');
patch('android/app/src/main/res/values/styles.xml',
  '<style name="AppTheme.NoActionBar" parent="Theme.AppCompat.DayNight.NoActionBar">',
  '<style name="AppTheme.NoActionBar" parent="Theme.AppCompat.DayNight.NoActionBar">\n        <item name="android:windowFullscreen">true</item>\n        <item name="android:windowLayoutInDisplayCutoutMode">shortEdges</item>');
