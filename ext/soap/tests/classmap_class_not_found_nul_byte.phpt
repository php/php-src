--TEST--
SOAP Classmap: "Class not found" fatal error is not truncated at a NUL byte in the class name
--EXTENSIONS--
soap
--INI--
soap.wsdl_cache_enabled=0
--FILE--
<?php
class TestSoapClient extends SoapClient {
    public function __doRequest($request, $location, $action, $version, $one_way = false, ?string $uriParserClass = null): string {
        return <<<XML
            <?xml version="1.0" encoding="UTF-8"?>
            <SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/" xmlns:ns1="http://schemas.nothing.com" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" SOAP-ENV:encodingStyle="http://schemas.xmlsoap.org/soap/encoding/">
            <SOAP-ENV:Body><ns1:dotest2Response><res xsi:type="ns1:book"/></ns1:dotest2Response></SOAP-ENV:Body>
            </SOAP-ENV:Envelope>
            XML;
    }
}

$client = new TestSoapClient(__DIR__ . '/classmap.wsdl', [
    'classmap' => ['book' => "foo\0bar"],
    'exceptions' => false,
]);
$client->dotest2('');
?>
--EXPECTF--
Fatal error: Class "foo%0bar" not found in %s on line %d
