--TEST--
SOAP error handler: unwinding fatal error in a from_xml callback is not followed by a second fault
--EXTENSIONS--
soap
zend_test
--FILE--
<?php
$request = <<<EOF
<?xml version="1.0" encoding="UTF-8"?>
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/" xmlns:ns1="http://localhost/server.php" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance"><SOAP-ENV:Body><ns1:test><p><a xsi:type="ns1:book">1</a><b>2</b></p></ns1:test></SOAP-ENV:Body></SOAP-ENV:Envelope>
EOF;

function book_from_xml($xml) {
    zend_test_error_unwind(E_ERROR, 'test error');
    echo "Not reached (from_xml)\n";
}

function test($p) {
    echo "Not reached (test)\n";
}

$server = new SoapServer(null, [
    'uri' => 'http://localhost/server.php',
    'typemap' => [[
        'type_ns' => 'http://localhost/server.php',
        'type_name' => 'book',
        'from_xml' => 'book_from_xml',
    ]],
]);
$server->addFunction('test');
$server->handle($request);
echo "Not reached (main)\n";

?>
--EXPECT--
<?xml version="1.0" encoding="UTF-8"?>
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/"><SOAP-ENV:Body><SOAP-ENV:Fault><faultcode>SOAP-ENV:Server</faultcode><faultstring>test error</faultstring></SOAP-ENV:Fault></SOAP-ENV:Body></SOAP-ENV:Envelope>
