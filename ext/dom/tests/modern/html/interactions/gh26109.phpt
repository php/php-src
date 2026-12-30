--TEST--
GH-26109 (Setting innerHTML on an element of a cloned Dom\HTMLDocument creates attributes without a name)
--EXTENSIONS--
dom
--CREDITS--
joemax-o360
--FILE--
<?php
$doc = Dom\HTMLDocument::createFromString('<!DOCTYPE html><html><body><p>x</p></body></html>', LIBXML_NOERROR);
$copy = $doc->cloneNode(true);
$div = $copy->createElement('div');
$div->innerHTML = '<a href="#">t</a>';
var_dump($div->firstChild->attributes->item(0)->name);
var_dump($div->innerHTML);
?>
--EXPECT--
string(4) "href"
string(17) "<a href="#">t</a>"
