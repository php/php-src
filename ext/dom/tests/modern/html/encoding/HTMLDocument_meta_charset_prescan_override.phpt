--TEST--
Dom\HTMLDocument: meta charset UTF-16 is decoded as UTF-8 and x-user-defined as windows-1252
--EXTENSIONS--
dom
--FILE--
<?php

function test(string $meta, string $text): void {
    $dom = Dom\HTMLDocument::createFromString("<!DOCTYPE html>$meta<p>$text</p>");
    echo $meta, ': ', $dom->charset, ' ', json_encode($dom->querySelector('p')?->textContent), "\n";
}

foreach (['utf-16', 'utf-16le', 'UTF-16BE'] as $charset) {
    test("<meta charset=\"$charset\">", "caf\u{E9}");
}
test('<meta http-equiv="Content-Type" content="text/html; charset=utf-16">', "caf\u{E9}");
test('<meta charset="x-user-defined">', "\x80");

echo "--- Unaffected charsets ---\n";
test('<meta charset="windows-1251">', "\xE9");
test('<meta charset="unknown">', "caf\u{E9}");

$dom = Dom\HTMLDocument::createFromString("\xFF\xFE" . implode("\0", str_split('<!DOCTYPE html><meta charset="utf-16"><p>bom</p>')) . "\0");
echo 'BOM: ', $dom->charset, ' ', $dom->querySelector('p')->textContent, "\n";

?>
--EXPECT--
<meta charset="utf-16">: UTF-8 "caf\u00e9"
<meta charset="utf-16le">: UTF-8 "caf\u00e9"
<meta charset="UTF-16BE">: UTF-8 "caf\u00e9"
<meta http-equiv="Content-Type" content="text/html; charset=utf-16">: UTF-8 "caf\u00e9"
<meta charset="x-user-defined">: windows-1252 "\u20ac"
--- Unaffected charsets ---
<meta charset="windows-1251">: windows-1251 "\u0439"
<meta charset="unknown">: UTF-8 "caf\u00e9"
BOM: UTF-16LE bom
