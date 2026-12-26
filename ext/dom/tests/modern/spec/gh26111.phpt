--TEST--
GH-26111 (Dom\Document::adoptNode() of a DocumentFragment leaves its children on the old document's namespaces)
--CREDITS--
joemax-o360
--EXTENSIONS--
dom
--FILE--
<?php

$html = Dom\HTMLDocument::createFromString('<p>x</p>', LIBXML_NOERROR);
$xml = Dom\XMLDocument::createFromString('<r/>');
$fragment = $html->createDocumentFragment();
$fragment->append($html->documentElement);
$xml->adoptNode($fragment);
unset($html);

echo $fragment->firstChild->namespaceURI, PHP_EOL;
$xml->documentElement->append($fragment);
unset($fragment);
echo $xml->saveXml(), PHP_EOL;

?>
--EXPECT--
http://www.w3.org/1999/xhtml
<?xml version="1.0" encoding="UTF-8"?>
<r><html xmlns="http://www.w3.org/1999/xhtml"><head></head><body><p>x</p></body></html></r>
