--TEST--
Dom\XMLDocument schema validation rejects duplicate xs:ID values set through the DOM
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

$setters = [
    'setAttribute' => fn($element, $value) => $element->setAttribute('id', $value),
    'setAttributeNS' => fn($element, $value) => $element->setAttributeNS(null, 'id', $value),
    'setAttributeNode' => function ($element, $value) {
        $attr = $element->ownerDocument->createAttribute('id');
        $attr->value = $value;
        $element->setAttributeNode($attr);
    },
];

$cases = [
    'unique' => ['<root><a/><a/></root>', ['x', 'y']],
    'duplicate' => ['<root><a/><a/></root>', ['x', 'x']],
    'duplicate of parsed' => ['<root><a id="x"/><a/></root>', [1 => 'x']],
];

libxml_use_internal_errors(true);

foreach ($setters as $name => $set) {
    echo "--- $name ---", PHP_EOL;
    foreach ($cases as $case => [$xml, $values]) {
        foreach (['schemaValidateSource' => $xsd, 'relaxNgValidateSource' => $rng] as $method => $schema) {
            $dom = Dom\XMLDocument::createFromString($xml);
            $elements = $dom->getElementsByTagName('a');
            foreach ($values as $i => $value) {
                $set($elements->item($i), $value);
            }
            echo "$case, $method: ";
            var_dump($dom->$method($schema));
        }
    }
}

?>
--EXPECT--
--- setAttribute ---
unique, schemaValidateSource: bool(true)
unique, relaxNgValidateSource: bool(true)
duplicate, schemaValidateSource: bool(false)
duplicate, relaxNgValidateSource: bool(false)
duplicate of parsed, schemaValidateSource: bool(false)
duplicate of parsed, relaxNgValidateSource: bool(false)
--- setAttributeNS ---
unique, schemaValidateSource: bool(true)
unique, relaxNgValidateSource: bool(true)
duplicate, schemaValidateSource: bool(false)
duplicate, relaxNgValidateSource: bool(false)
duplicate of parsed, schemaValidateSource: bool(false)
duplicate of parsed, relaxNgValidateSource: bool(false)
--- setAttributeNode ---
unique, schemaValidateSource: bool(true)
unique, relaxNgValidateSource: bool(true)
duplicate, schemaValidateSource: bool(false)
duplicate, relaxNgValidateSource: bool(false)
duplicate of parsed, schemaValidateSource: bool(false)
duplicate of parsed, relaxNgValidateSource: bool(false)
