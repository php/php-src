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
    echo $e::class, ": ", $e->getMessage(), "\n";
}
echo $doc->saveXml(), "\n";

$doc = Dom\XMLDocument::createFromString('<r><p><a/></p><q/></r>');
$a = $doc->documentElement->firstElementChild->firstElementChild;
try {
    $a->insertAdjacentElement(Dom\AdjacentPosition::AfterBegin, $a);
} catch (DOMException $e) {
    echo $e::class, ": ", $e->getMessage(), "\n";
}
try {
    $a->insertAdjacentElement(Dom\AdjacentPosition::BeforeEnd, $a);
} catch (DOMException $e) {
    echo $e::class, ": ", $e->getMessage(), "\n";
}
echo $doc->saveXml(), "\n";

$p = $a->parentNode;
try {
    $a->insertAdjacentElement(Dom\AdjacentPosition::BeforeBegin, $p);
} catch (DOMException $e) {
    echo $e::class, ": ", $e->getMessage(), "\n";
}
echo $doc->saveXml(), "\n";

$other = Dom\XMLDocument::createFromString('<o><e/></o>');
$e = $other->documentElement->firstChild;
try {
    $doc->documentElement->insertAdjacentElement(Dom\AdjacentPosition::BeforeBegin, $e);
} catch (DOMException $ex) {
    echo $ex::class, ": ", $ex->getMessage(), "\n";
}
echo $other->saveXml(), "\n";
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
DOMException: Cannot have more than one element child in a document
<?xml version="1.0" encoding="UTF-8"?>
<r><x/><a/><y/></r>
DOMException: Hierarchy Request Error
DOMException: Hierarchy Request Error
<?xml version="1.0" encoding="UTF-8"?>
<r><p><a/></p><q/></r>
DOMException: Hierarchy Request Error
<?xml version="1.0" encoding="UTF-8"?>
<r><p><a/></p><q/></r>
DOMException: Cannot have more than one element child in a document
<?xml version="1.0" encoding="UTF-8"?>
<o><e/></o>
