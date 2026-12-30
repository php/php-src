--TEST--
HTMLDocument parsing of a truncated markup declaration open
--EXTENSIONS--
dom
--FILE--
<?php

function split_at_chunk(string $before, string $after): string {
    return str_repeat(' ', 4096 - strlen($before)) . $before . $after;
}

foreach ([
    'hello<!',
    'hello<![CD',
    '<p>hello<![CDATA[x]]>',
    split_at_chunk('<p>hello<![', 'CDATA[x]]>'),
    split_at_chunk('<p>hello<![CD', 'ATA[x]]>'),
] as $html) {
    echo Dom\HTMLDocument::createFromString($html, LIBXML_NOERROR)->body->innerHTML, "\n";
}

?>
--EXPECT--
hello<!---->
hello<!--[CD-->
<p>hello<!--[CDATA[x]]--></p>
<p>hello<!--[CDATA[x]]--></p>
<p>hello<!--[CDATA[x]]--></p>
