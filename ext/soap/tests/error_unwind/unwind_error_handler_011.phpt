--TEST--
SOAP error handler: unwinding fatal error in __get() during response serialization is not followed by a second fault
--EXTENSIONS--
soap
zend_test
--INI--
soap.wsdl_cache_enabled=0
--FILE--
<?php
$request = <<<EOF
<?xml version="1.0" encoding="UTF-8"?>
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/" xmlns:ns1="http://schemas.nothing.com" xmlns:xsd="http://www.w3.org/2001/XMLSchema" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance"><SOAP-ENV:Body><ns1:dotest2><dotest2 xsi:type="xsd:string">???</dotest2></ns1:dotest2></SOAP-ENV:Body></SOAP-ENV:Envelope>
EOF;

class Book {
    public function __get($name) {
        /* Fatal error that unwinds the stack through the encoder instead of
         * bailing out. The encoder then fails to find the property with a
         * second fatal error, which must not result in a second fault. */
        zend_test_error_unwind(E_ERROR, 'test error');
        echo "Not reached (__get)\n";
    }
}

class Service {
    public function dotest2($str) {
        return new Book;
    }
}

$server = new SoapServer(__DIR__ . '/../classmap.wsdl');
$server->setClass('Service');
$server->handle($request);
echo "Not reached (main)\n";

?>
--EXPECT--
<?xml version="1.0" encoding="UTF-8"?>
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/"><SOAP-ENV:Body><SOAP-ENV:Fault><faultcode>SOAP-ENV:Server</faultcode><faultstring>test error</faultstring></SOAP-ENV:Fault></SOAP-ENV:Body></SOAP-ENV:Envelope>
