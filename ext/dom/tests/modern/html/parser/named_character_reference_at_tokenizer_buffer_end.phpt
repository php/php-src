--TEST--
HTMLDocument parsing of a named character reference that decodes longer than its source at the end of the tokenizer buffer
--EXTENSIONS--
dom
--FILE--
<?php

for ($length = 16370; $length < 16390; $length++) {
    $dom = Dom\HTMLDocument::createFromString('<p>' . str_repeat('a', $length) . '&nGt;', LIBXML_NOERROR);
    if ($dom->body->textContent !== str_repeat('a', $length) . "\u{226B}\u{20D2}") {
        echo "Mismatch at $length\n";
    }
}

echo "Done\n";

?>
--EXPECT--
Done
