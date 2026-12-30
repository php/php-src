--TEST--
GH-26452 (Dom\XMLDocument::saveXml() drops a needed xmlns declaration when a prefix is rebound)
--CREDITS--
jack-worman
--EXTENSIONS--
dom
--FILE--
<?php

function dump(Dom\XMLDocument $dom, string $selector): void {
    $xml = $dom->saveXml($dom->documentElement);
    echo $xml, PHP_EOL;

    $before = $dom->querySelector($selector);
    $after = Dom\XMLDocument::createFromString($xml)->querySelector($selector);
    var_dump($before->namespaceURI === $after->namespaceURI);
}

echo "--- Element with rebound prefix ---", PHP_EOL;
$dom = Dom\XMLDocument::createFromString('<root xmlns:p="urn:1"><parent xmlns:p="urn:2"><p:child xmlns:p="urn:1"/></parent></root>');
dump($dom, 'parent > *');

echo "--- Attribute in shadowed namespace ---", PHP_EOL;
$dom = Dom\XMLDocument::createFromString('<root xmlns:p="urn:1"><parent xmlns:p="urn:2"><child p:id="2"/></parent></root>');
$dom->querySelector('child')->setAttributeNS('urn:1', 'q:id', '1');
dump($dom, 'child');

echo "--- Without xmlns attributes ---", PHP_EOL;
$dom = Dom\XMLDocument::createEmpty();
$root = $dom->appendChild($dom->createElementNS('urn:1', 'p:root'));
$child = $root->appendChild($dom->createElementNS('urn:2', 'p:child'));
$child->appendChild($dom->createElementNS('urn:1', 'p:grandchild'));
dump($dom, 'grandchild');

echo "--- Siblings after a rebound prefix ---", PHP_EOL;
$dom = Dom\XMLDocument::createFromString('<root xmlns:p="urn:1" xmlns:q="urn:1"><a xmlns:p="urn:2"><q:b/><p:c/></a><p:d/></root>');
dump($dom, 'd');

echo "--- Attribute conflicting with the inherited prefix of its element ---", PHP_EOL;
$dom = Dom\XMLDocument::createFromString('<root xmlns:p="urn:1"><p:child/></root>');
$dom->querySelector('child')->setAttributeNS('urn:2', 'p:id', '1');
dump($dom, 'child');

echo "--- Attribute conflicting with the inherited prefix of another attribute ---", PHP_EOL;
$dom = Dom\XMLDocument::createFromString('<root xmlns:p="urn:1"><child p:a="1"/></root>');
$dom->querySelector('child')->setAttributeNS('urn:2', 'p:b', '2');
dump($dom, 'child');

echo "--- Generated prefix conflicting with an inherited prefix ---", PHP_EOL;
$dom = Dom\XMLDocument::createFromString('<ns1:root xmlns:ns1="urn:1"><ns1:child/></ns1:root>');
$dom->querySelector('child')->setAttributeNS('urn:2', 'id', '1');
dump($dom, 'child');

?>
--EXPECT--
--- Element with rebound prefix ---
<root xmlns:p="urn:1"><parent xmlns:p="urn:2"><p:child xmlns:p="urn:1"/></parent></root>
bool(true)
--- Attribute in shadowed namespace ---
<root xmlns:p="urn:1"><parent xmlns:p="urn:2"><child p:id="2" xmlns:q="urn:1" q:id="1"/></parent></root>
bool(true)
--- Without xmlns attributes ---
<p:root xmlns:p="urn:1"><p:child xmlns:p="urn:2"><p:grandchild xmlns:p="urn:1"/></p:child></p:root>
bool(true)
--- Siblings after a rebound prefix ---
<root xmlns:p="urn:1" xmlns:q="urn:1"><a xmlns:p="urn:2"><q:b/><p:c/></a><p:d/></root>
bool(true)
--- Attribute conflicting with the inherited prefix of its element ---
<root xmlns:p="urn:1"><p:child xmlns:ns1="urn:2" ns1:id="1"/></root>
bool(true)
--- Attribute conflicting with the inherited prefix of another attribute ---
<root xmlns:p="urn:1"><child p:a="1" xmlns:ns1="urn:2" ns1:b="2"/></root>
bool(true)
--- Generated prefix conflicting with an inherited prefix ---
<ns1:root xmlns:ns1="urn:1"><ns1:child xmlns:ns2="urn:2" ns2:id="1"/></ns1:root>
bool(true)
