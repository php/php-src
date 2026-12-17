--TEST--
GHSA-2j6r-mvv5-p6pf: Stack overflow on a deep chain of schema attributeGroup references
--EXTENSIONS--
soap
--INI--
soap.wsdl_cache_enabled=0
--FILE--
<?php
function server(int $n): void
{
    $groups = '';
    for ($i = 1; $i <= $n; $i++) {
        $inner = $i < $n ? '<attributeGroup ref="tns:A' . ($i + 1) . '"/>' : '';
        $groups .= '<attributeGroup name="A' . $i . '"><attribute name="a' . $i . '" type="string"/>' . $inner . '</attributeGroup>';
    }

    $file = __DIR__ . '/GHSA-2j6r-mvv5-p6pf-attrgroup.wsdl';
    file_put_contents($file, <<<WSDL
    <?xml version="1.0"?>
    <definitions xmlns="http://schemas.xmlsoap.org/wsdl/" xmlns:tns="urn:test" xmlns:xsd="http://www.w3.org/2001/XMLSchema" xmlns:soap="http://schemas.xmlsoap.org/wsdl/soap/" targetNamespace="urn:test">
     <types>
      <xsd:schema targetNamespace="urn:test" xmlns="http://www.w3.org/2001/XMLSchema">
       $groups
       <element name="root"><complexType><attributeGroup ref="tns:A1"/></complexType></element>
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

    new SoapServer($file);
    echo "$n attributeGroups: loaded\n";
}

server(10);
server(2000);
server(2100);
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/GHSA-2j6r-mvv5-p6pf-attrgroup.wsdl');
?>
--EXPECT--
10 attributeGroups: loaded
2000 attributeGroups: loaded
<?xml version="1.0" encoding="UTF-8"?>
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/"><SOAP-ENV:Body><SOAP-ENV:Fault><faultcode>WSDL</faultcode><faultstring>SoapServer::__construct(): Parsing Schema: nesting level too deep</faultstring></SOAP-ENV:Fault></SOAP-ENV:Body></SOAP-ENV:Envelope>
