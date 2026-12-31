--TEST--
SOAP error handler: fatal error while serializing fault is not ignored
--CREDITS--
iliaal
--EXTENSIONS--
soap
zend_test
--FILE--
<?php

function to_xml($o) { zend_test_error_unwind(E_ERROR, 'test error'); }

class S {
    function test() {
        return new SoapFault('Server', 'my fault', null,
            ['d' => new SoapVar(new stdClass, SOAP_ENC_OBJECT, 'book', 'http://t/')]);
    }
}
$s = new SoapServer(null, ['uri' => 'http://t/', 'typemap' => [
    ['type_ns' => 'http://t/', 'type_name' => 'book', 'to_xml' => 'to_xml']]]);
$s->setClass('S');
$s->handle('<e:Envelope xmlns:e="http://schemas.xmlsoap.org/soap/envelope/"><e:Body><n:test xmlns:n="http://t/"/></e:Body></e:Envelope>');
echo "after handle\n";

?>
--EXPECT--
<?xml version="1.0" encoding="UTF-8"?>
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/"><SOAP-ENV:Body><SOAP-ENV:Fault><faultcode>SOAP-ENV:Server</faultcode><faultstring>test error</faultstring></SOAP-ENV:Fault></SOAP-ENV:Body></SOAP-ENV:Envelope>
