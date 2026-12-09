--TEST--
DOMElement::setAttributeNode() and setAttributeNS() match the existing attribute by namespace
--EXTENSIONS--
dom
--FILE--
<?php

echo "--- setAttributeNode() replaces the attribute of the same namespace ---\n";
$doc = new DOMDocument;
$doc->loadXML('<r xmlns:a="urn:a" xmlns:b="urn:b"><e a:foo="A" b:foo="B"/></r>');
$e = $doc->documentElement->firstChild;
$oldA = $e->getAttributeNodeNS('urn:a', 'foo');
$oldB = $e->getAttributeNodeNS('urn:b', 'foo');
$new = $doc->createAttributeNS('urn:b', 'b:foo');
$new->value = 'NEW';
$ret = $e->setAttributeNode($new);
var_dump($ret === $oldB);
var_dump($oldB->nodeName, $oldB->value, $oldB->ownerElement);
var_dump($oldA->ownerElement === $e);
var_dump($e->getAttributeNS('urn:a', 'foo'), $e->getAttributeNS('urn:b', 'foo'));
echo $doc->saveXML($e), "\n";

echo "--- setAttributeNode() with the attribute already set ---\n";
var_dump($e->setAttributeNode($new));
echo $doc->saveXML($e), "\n";

echo "--- setAttributeNode() without an attribute of the same namespace ---\n";
$doc = new DOMDocument;
$doc->loadXML('<r xmlns:a="urn:a" xmlns:b="urn:b"><e a:foo="A"/></r>');
$e = $doc->documentElement->firstChild;
$oldA = $e->getAttributeNodeNS('urn:a', 'foo');
$new = $doc->createAttributeNS('urn:b', 'b:foo');
$new->value = 'NEW';
$ret = $e->setAttributeNode($new);
var_dump($ret === $oldA);
var_dump($oldA->nodeName, $oldA->value, $oldA->ownerElement);
echo $doc->saveXML($e), "\n";

echo "--- setAttributeNS() with an empty namespace, namespaced attribute first ---\n";
$doc = new DOMDocument;
$doc->loadXML('<r xmlns:a="urn:a"><e a:foo="A" foo="plain"/></r>');
$e = $doc->documentElement->firstChild;
$nsText = $e->getAttributeNodeNS('urn:a', 'foo')->firstChild;
$plainText = $e->getAttributeNode('foo')->firstChild;
$e->setAttributeNS('', 'foo', 'v');
var_dump($nsText->nodeValue, $nsText->parentNode->nodeName);
var_dump($plainText->nodeValue, $plainText->parentNode);
var_dump($e->getAttributeNS('urn:a', 'foo'), $e->getAttribute('foo'));
echo $doc->saveXML($e), "\n";

echo "--- setAttributeNS() with an empty namespace, only a namespaced attribute ---\n";
$doc = new DOMDocument;
$doc->loadXML('<r xmlns:a="urn:a"><e a:foo="A"/></r>');
$e = $doc->documentElement->firstChild;
$nsText = $e->getAttributeNodeNS('urn:a', 'foo')->firstChild;
$e->setAttributeNS('', 'foo', 'v');
var_dump($nsText->nodeValue, $nsText->parentNode->nodeName);
echo $doc->saveXML($e), "\n";

?>
--EXPECT--
--- setAttributeNode() replaces the attribute of the same namespace ---
bool(true)
string(5) "b:foo"
string(1) "B"
NULL
bool(true)
string(1) "A"
string(3) "NEW"
<e a:foo="A" b:foo="NEW"/>
--- setAttributeNode() with the attribute already set ---
NULL
<e a:foo="A" b:foo="NEW"/>
--- setAttributeNode() without an attribute of the same namespace ---
bool(true)
string(5) "a:foo"
string(1) "A"
NULL
<e b:foo="NEW"/>
--- setAttributeNS() with an empty namespace, namespaced attribute first ---
string(1) "A"
string(5) "a:foo"
string(5) "plain"
NULL
string(1) "A"
string(1) "v"
<e a:foo="A" foo="v"/>
--- setAttributeNS() with an empty namespace, only a namespaced attribute ---
string(1) "A"
string(5) "a:foo"
<e a:foo="A" foo="v"/>
