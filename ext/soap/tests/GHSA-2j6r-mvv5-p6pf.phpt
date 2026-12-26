--TEST--
GHSA-2j6r-mvv5-p6pf: Stack overflow on a deep chain of schema group references
--EXTENSIONS--
soap
--INI--
soap.wsdl_cache_enabled=0
--FILE--
<?php
function chain(int $n, int $sequences = 1, bool $reverse = false): string
{
    $groups = [];
    for ($i = 1; $i <= $n; $i++) {
        $inner = $i < $n ? '<group ref="tns:g' . ($i + 1) . '"/>' : '<element name="leaf" type="string"/>';
        $groups[] = '<group name="g' . $i . '">' . str_repeat('<sequence>', $sequences) . $inner . str_repeat('</sequence>', $sequences) . '</group>';
    }

    return implode('', $reverse ? array_reverse($groups) : $groups);
}

function siblings(int $n): string
{
    $groups = '';
    for ($i = 1; $i <= $n; $i++) {
        $groups .= '<group name="s' . $i . '"><sequence><element name="e' . $i . '" type="string"/></sequence></group>';
    }

    return $groups . '<group name="g1"><sequence><group ref="tns:s1"/><group ref="tns:s' . $n . '"/></sequence></group>';
}

$file = __DIR__ . '/GHSA-2j6r-mvv5-p6pf.wsdl';
$cases = [
    'chain of 10' => chain(10),
    'chain of 500' => chain(500),
    'chain of 600' => chain(600),
    'reversed chain of 600' => chain(600, reverse: true),
    'reversed chain of 1000' => chain(1000, reverse: true),
    'chain of 63 with 30 nested sequences' => chain(63, sequences: 30),
    '5000 sibling groups' => siblings(5000),
];

foreach ($cases as $name => $groups) {
    file_put_contents($file, <<<WSDL
    <?xml version="1.0"?>
    <definitions xmlns="http://schemas.xmlsoap.org/wsdl/" xmlns:tns="urn:test" xmlns:xsd="http://www.w3.org/2001/XMLSchema" xmlns:soap="http://schemas.xmlsoap.org/wsdl/soap/" targetNamespace="urn:test">
     <types>
      <xsd:schema targetNamespace="urn:test" xmlns="http://www.w3.org/2001/XMLSchema">
       $groups
       <element name="root"><complexType><group ref="tns:g1"/></complexType></element>
      </xsd:schema>
     </types>
     <message name="m"><part name="p" element="tns:root"/></message>
     <portType name="pt"><operation name="op"><input message="tns:m"/></operation></portType>
     <binding name="b" type="tns:pt"><soap:binding style="document" transport="http://schemas.xmlsoap.org/soap/http"/>
      <operation name="op"><soap:operation soapAction=""/><input><soap:body use="literal"/></input></operation>
     </binding>
     <service name="s"><port name="p1" binding="tns:b"><soap:address location="http://localhost/x"/></port></service>
    </definitions>
    WSDL);

    echo "$name: ";
    try {
        $client = new SoapClient($file);
        var_dump($client->__getTypes());
    } catch (Throwable $e) {
        echo $e::class, ": ", $e->getMessage(), "\n";
    }
}
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/GHSA-2j6r-mvv5-p6pf.wsdl');
?>
--EXPECT--
chain of 10: array(1) {
  [0]=>
  string(29) "struct root {
 string leaf;
}"
}
chain of 500: array(1) {
  [0]=>
  string(29) "struct root {
 string leaf;
}"
}
chain of 600: SoapFault: SoapClient::__construct(): Parsing Schema: nesting level too deep
reversed chain of 600: array(1) {
  [0]=>
  string(29) "struct root {
 string leaf;
}"
}
reversed chain of 1000: SoapFault: SoapClient::__construct(): Parsing Schema: nesting level too deep
chain of 63 with 30 nested sequences: SoapFault: SoapClient::__construct(): Parsing Schema: nesting level too deep
5000 sibling groups: array(1) {
  [0]=>
  string(42) "struct root {
 string e1;
 string e5000;
}"
}
