--TEST--
replaceChild() of the doctype with a non-doctype node
--EXTENSIONS--
dom
--FILE--
<?php

$doc = new DOMDocument();
$doc->loadXML('<!DOCTYPE root><root/>');
$doc->replaceChild($doc->createComment('x'), $doc->doctype);
var_dump($doc->doctype);
echo $doc->saveXML();

$doc = new DOMDocument();
$doc->loadXML('<!DOCTYPE root><root/>');
$doc->replaceChild($doc->createProcessingInstruction('p', 'v'), $doc->doctype);
var_dump($doc->doctype);
echo $doc->saveXML();

$doc = Dom\XMLDocument::createFromString('<!DOCTYPE root><root/>');
$doc->replaceChild($doc->createComment('x'), $doc->doctype);
var_dump($doc->doctype);
echo $doc->saveXml(), "\n";

$doc = Dom\HTMLDocument::createFromString('<!DOCTYPE html><html></html>', LIBXML_NOERROR);
$doc->replaceChild($doc->createComment('x'), $doc->doctype);
var_dump($doc->doctype);
echo $doc->saveHtml(), "\n";

?>
--EXPECT--
NULL
<?xml version="1.0"?>
<!--x-->
<root/>
NULL
<?xml version="1.0"?>
<?p v?>
<root/>
NULL
<?xml version="1.0" encoding="UTF-8"?>
<!--x--><root/>
NULL
<!--x--><html><head></head><body></body></html>
