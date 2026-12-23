--TEST--
Entity references with stale entity declaration 04
--EXTENSIONS--
dom
--FILE--
<?php

$dom = new DOMDocument;
$dom->loadXML(<<<XML
<!DOCTYPE foo [
<!ENTITY foo "bar">
]>
<foo attr="x&foo;y">x&foo;y</foo>
XML);

$dom->removeChild($dom->doctype);

var_dump($dom->documentElement->textContent);
var_dump($dom->documentElement->nodeValue);
var_dump($dom->documentElement->getAttribute('attr'));
var_dump((new DOMXPath($dom))->evaluate('string(/foo)'));
var_dump($dom->documentElement->firstChild->nextSibling->firstChild);
echo $dom->saveXML();

?>
--EXPECT--
string(2) "xy"
string(2) "xy"
string(2) "xy"
string(2) "xy"
NULL
<?xml version="1.0"?>
<foo attr="x&foo;y">x&foo;y</foo>
