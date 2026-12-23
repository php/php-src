--TEST--
SOAP error handler: fault is sent when an E_UNWIND error unwinds through the response serialization
--EXTENSIONS--
soap
--FILE--
<?php
$request = <<<EOF
<?xml version="1.0" encoding="UTF-8"?>
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/" xmlns:ns1="http://localhost/server.php" xmlns:xsd="http://www.w3.org/2001/XMLSchema" xmlns:SOAP-ENC="http://schemas.xmlsoap.org/soap/encoding/" SOAP-ENV:encodingStyle="http://schemas.xmlsoap.org/soap/encoding/"><SOAP-ENV:Body><ns1:test/></SOAP-ENV:Body></SOAP-ENV:Envelope>
EOF;

function book_to_xml($book) {
    /* Throws an UnwindExit */
    class_alias('stdClass', 'self');
    echo "Not reached (to_xml)\n";
}

class Service {
    public function test() {
        return new SoapVar(new stdClass, null, 'book', 'http://localhost/server.php');
    }
}

$server = new SoapServer(null, [
    'uri' => 'http://localhost/server.php',
    'send_errors' => 0,
    'typemap' => [[
        'type_ns' => 'http://localhost/server.php',
        'type_name' => 'book',
        'to_xml' => 'book_to_xml',
    ]],
]);
$server->setClass('Service');
$server->handle($request);
echo "Not reached (main)\n";

?>
--EXPECT--
<?xml version="1.0" encoding="UTF-8"?>
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/"><SOAP-ENV:Body><SOAP-ENV:Fault><faultcode>SOAP-ENV:Server</faultcode><faultstring>Internal Error</faultstring></SOAP-ENV:Fault></SOAP-ENV:Body></SOAP-ENV:Envelope>
