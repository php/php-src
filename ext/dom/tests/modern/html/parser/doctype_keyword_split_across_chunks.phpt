--TEST--
HTMLDocument parsing of a DOCTYPE PUBLIC or SYSTEM keyword split across input chunks
--EXTENSIONS--
dom
--FILE--
<?php

function split_at_chunk(string $before, string $after): string {
    return str_repeat(' ', 4096 - strlen($before)) . $before . $after;
}

foreach ([
    '<!DOCTYPE html PUBLIC"-//W3C//DTD HTML 4.01//EN">',
    split_at_chunk('<!DOCTYPE html PUB', 'LIC"-//W3C//DTD HTML 4.01//EN">'),
    split_at_chunk('<!DOCTYPE html PUB', 'LIC "-//W3C//DTD HTML 4.01//EN">'),
    split_at_chunk('<!DOCTYPE html SYS', 'TEM"about:legacy-compat">'),
    split_at_chunk('<!DOCTYPE html SYS', 'TEM \'about:legacy-compat\'>'),
] as $html) {
    $doctype = Dom\HTMLDocument::createFromString($html, LIBXML_NOERROR)->doctype;
    var_dump($doctype->publicId, $doctype->systemId);
}

?>
--EXPECT--
string(25) "-//W3C//DTD HTML 4.01//EN"
string(0) ""
string(25) "-//W3C//DTD HTML 4.01//EN"
string(0) ""
string(25) "-//W3C//DTD HTML 4.01//EN"
string(0) ""
string(0) ""
string(19) "about:legacy-compat"
string(0) ""
string(19) "about:legacy-compat"
