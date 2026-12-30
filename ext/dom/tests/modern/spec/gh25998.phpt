--TEST--
GH-25998: Dom\Element::setIdAttributeNS() rejects null for $namespace
--EXTENSIONS--
dom
--FILE--
<?php

$dom = Dom\XMLDocument::createFromString('<root xmlns:p="urn:p"><a key="x"/><b p:key="y"/></root>');
$a = $dom->documentElement->firstElementChild;
$b = $a->nextElementSibling;

$a->setIdAttributeNS(null, 'key', true);
var_dump($dom->getElementById('x') === $a);
$a->setIdAttributeNS(null, 'key', false);
var_dump($dom->getElementById('x'));
$a->setIdAttributeNS('', 'key', true);
var_dump($dom->getElementById('x') === $a);

$b->setIdAttributeNS('urn:p', 'key', true);
var_dump($dom->getElementById('y') === $b);

try {
    $b->setIdAttributeNS(null, 'key', true);
} catch (DOMException $e) {
    echo $e->getMessage(), "\n";
}

?>
--EXPECT--
bool(true)
NULL
bool(true)
bool(true)
Not Found Error
