#!/usr/bin/env python3
"""Keep APK, bundle, Java classes and JNI exports on the same package ID."""
from pathlib import Path
import re
import xml.etree.ElementTree as ET

root = Path(__file__).resolve().parent.parent
manifest = ET.parse(root / 'platform/android/AndroidManifest.xml').getroot()
android = '{http://schemas.android.com/apk/res/android}'
assert manifest.get('package') == 'com.enjoer'
app = manifest.find('application')
assert app is not None and app.get(android + 'label') == 'Enjoer'
assert app.find('activity').get(android + 'name') == 'com.enjoer.GameActivity'
assert app.find('service').get(android + 'name') == 'com.enjoer.PresenceJobService'
gradle = (root / 'android-bundle/app/build.gradle').read_text()
assert "namespace 'com.enjoer'" in gradle
assert "applicationId 'com.enjoer'" in gradle
for cls in ('GameActivity', 'GameNotifier', 'PresenceJobService'):
    java = (root / f'platform/android/java/com/enjoer/{cls}.java').read_text()
    assert re.search(r'^package com\.enjoer;', java, re.M)
for path, methods in {
    'src/platform/android/android_main.c': ('nativePickedFd', 'nativeSavedFd'),
    'src/platform/android/keyboard.inc': ('nativeBackspaceKey', 'nativeReplaceText', 'nativeSubmitText', 'nativeKeyboardHidden'),
    'src/platform/android/presence_job.inc': ('nativePresence',),
}.items():
    source = (root / path).read_text()
    for method in methods:
        cls = 'PresenceJobService' if method == 'nativePresence' else 'GameActivity'
        assert f'Java_com_enjoer_{cls}_{method}' in source
print('Android identity and JNI exports: OK')
