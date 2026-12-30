--TEST--
Dom\XMLDocument schema validation with an error handler removing an id attribute
--CREDITS--
David Carlier
--EXTENSIONS--
dom
--FILE--
<?php

$xsd = <<<XML
<xs:schema xmlns:xs="http://www.w3.org/2001/XMLSchema">
  <xs:element name="root"><xs:complexType><xs:sequence>
    <xs:element name="a" maxOccurs="unbounded"><xs:complexType>
      <xs:attribute name="id" type="xs:ID"/>
    </xs:complexType></xs:element>
  </xs:sequence></xs:complexType></xs:element>
</xs:schema>
XML;

$rng = <<<XML
<element name="root" xmlns="http://relaxng.org/ns/structure/1.0" datatypeLibrary="http://www.w3.org/2001/XMLSchema-datatypes">
  <oneOrMore>
    <element name="a"><attribute name="id"><data type="ID"/></attribute></element>
  </oneOrMore>
</element>
XML;

foreach (['schemaValidateSource' => $xsd, 'relaxNgValidateSource' => $rng] as $method => $schema) {
    $dom = Dom\XMLDocument::createFromString('<root><a/><a/></root>');
    $first = $dom->documentElement->firstElementChild;
    $first->setAttribute('id', 'x');
    $first->nextElementSibling->setAttribute('id', '1');

    set_error_handler(function () use ($first) {
        $first->removeAttribute('id');
        return true;
    });
    var_dump($dom->$method($schema));
    restore_error_handler();

    var_dump($dom->getElementById('x'));
}

?>
--EXPECT--
bool(false)
NULL
bool(false)
NULL
