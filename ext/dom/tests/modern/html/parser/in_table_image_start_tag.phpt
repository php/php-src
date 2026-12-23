--TEST--
HTMLDocument parsing of an <image> start tag in table insertion mode
--EXTENSIONS--
dom
--FILE--
<?php

foreach ([
    '<table><image src=x></table>',
    '<table><image src=x><tr><td>a</table>',
    '<table><tr><td><image src=x></table>',
] as $html) {
    echo Dom\HTMLDocument::createFromString($html, LIBXML_NOERROR)->body->innerHTML, "\n";
}

?>
--EXPECT--
<img src="x"><table></table>
<img src="x"><table><tbody><tr><td>a</td></tr></tbody></table>
<table><tbody><tr><td><img src="x"></td></tr></tbody></table>
