--TEST--
replaceChild() inserting a doctype at the document level registers the internal subset
--EXTENSIONS--
dom
--FILE--
<?php

$impl = new DOMImplementation();

$doc = new DOMDocument();
$doc->loadXML('<!--c--><root/>');
$doc->replaceChild($impl->createDocumentType('root'), $doc->firstChild);
var_dump($doc->doctype->name);
try {
    $doc->appendChild($impl->createDocumentType('second'));
} catch (\Throwable $e) {
    echo $e::class, ": ", $e->getMessage(), "\n";
}
echo $doc->saveXML();

$doc = new DOMDocument();
$doc->loadXML('<!DOCTYPE root><!--c--><root/>');
$doc->replaceChild($doc->doctype, $doc->childNodes[1]);
var_dump($doc->doctype->name);
try {
    $doc->appendChild($impl->createDocumentType('second'));
} catch (\Throwable $e) {
    echo $e::class, ": ", $e->getMessage(), "\n";
}
echo $doc->saveXML();

?>
--EXPECT--
string(4) "root"
DOMException: A document may only contain one document type
<?xml version="1.0"?>
<!DOCTYPE root>
<root/>
string(4) "root"
DOMException: A document may only contain one document type
<?xml version="1.0"?>
<!DOCTYPE root>
<root/>
