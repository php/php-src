--TEST--
GH-26108 (insertAdjacentElement() with the element itself as argument segfaults (beforebegin / afterend))
--EXTENSIONS--
dom
--CREDITS--
joemax-o360
--FILE--
<?php
$dom = new DOMDocument();
$dom->loadXML('<r><a/></r>');
$a = $dom->documentElement->firstChild;
var_dump($a->insertAdjacentElement('beforebegin', $a) === $a);
var_dump($a->insertAdjacentElement('afterend', $a) === $a);
echo $dom->saveXML();

$doc = Dom\XMLDocument::createFromString('<r><x/><a/><y/></r>');
$a = $doc->documentElement->firstElementChild->nextElementSibling;
var_dump($a->insertAdjacentElement(Dom\AdjacentPosition::BeforeBegin, $a) === $a);
var_dump($a->insertAdjacentElement(Dom\AdjacentPosition::AfterEnd, $a) === $a);
echo $doc->saveXml(), "\n";

try {
    $doc->documentElement->insertAdjacentElement(Dom\AdjacentPosition::BeforeBegin, $doc->documentElement);
} catch (DOMException $e) {
    echo $e->getMessage(), "\n";
}
echo $doc->saveXml(), "\n";
?>
--EXPECT--
bool(true)
bool(true)
<?xml version="1.0"?>
<r><a/></r>
bool(true)
bool(true)
<?xml version="1.0" encoding="UTF-8"?>
<r><x/><a/><y/></r>
Cannot have more than one element child in a document
<?xml version="1.0" encoding="UTF-8"?>
<r><x/><a/><y/></r>
