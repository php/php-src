--TEST--
HTMLDocument parsing of a CDATA keyword in foreign content split across input chunks
--EXTENSIONS--
dom
--FILE--
<?php

function split_at_chunk(string $before, string $after): string {
    return str_repeat(' ', 4096 - strlen($before)) . $before . $after;
}

foreach ([
    '<svg><![CDATA[x]]></svg>',
    '<svg><![cdata[x]]></svg>',
    split_at_chunk('<svg><![CD', 'ATA[x]]></svg>'),
    split_at_chunk('<svg><![cd', 'ata[x]]></svg>'),
    split_at_chunk('<svg><![cdata', '[x]]></svg>'),
] as $html) {
    echo Dom\HTMLDocument::createFromString($html, LIBXML_NOERROR)->body->innerHTML, "\n";
}

?>
--EXPECT--
<svg>x</svg>
<svg><!--[cdata[x]]--></svg>
<svg>x</svg>
<svg><!--[cdata[x]]--></svg>
<svg><!--[cdata[x]]--></svg>
