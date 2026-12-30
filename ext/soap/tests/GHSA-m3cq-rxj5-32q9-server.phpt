--TEST--
GHSA-m3cq-rxj5-32q9: SoapServer rejects a self-referential global attribute from an unused imported schema
--EXTENSIONS--
soap
--FILE--
<?php
new SoapServer(__DIR__ . '/GHSA-m3cq-rxj5-32q9/server.wsdl', ['cache_wsdl' => WSDL_CACHE_NONE]);
echo "unreachable\n";
?>
--EXPECT--
<?xml version="1.0" encoding="UTF-8"?>
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/"><SOAP-ENV:Body><SOAP-ENV:Fault><faultcode>WSDL</faultcode><faultstring>SoapServer::__construct(): Parsing Schema: recursive attribute 'ref' attribute 'urn:cycle:A'</faultstring></SOAP-ENV:Fault></SOAP-ENV:Body></SOAP-ENV:Envelope>
