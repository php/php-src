--TEST--
SOAP error handler: SoapServer::handle() does not discard user output buffer after an E_UNWIND error
--EXTENSIONS--
soap
--FILE--
<?php
$request = <<<EOF
<?xml version="1.0" encoding="UTF-8"?>
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/" xmlns:ns1="http://localhost/server.php" xmlns:xsd="http://www.w3.org/2001/XMLSchema" xmlns:SOAP-ENC="http://schemas.xmlsoap.org/soap/encoding/" SOAP-ENV:encodingStyle="http://schemas.xmlsoap.org/soap/encoding/"><SOAP-ENV:Body><ns1:test/></SOAP-ENV:Body></SOAP-ENV:Envelope>
EOF;

class Service {
    public function __construct() {
        echo "Constructor output\n";
        /* Throws an UnwindExit */
        class_alias('stdClass', 'self');
        echo "Not reached (constructor)\n";
    }

    public function test() {
        echo "Not reached (test)\n";
    }
}

ob_start(function ($buffer) {
    return 'ob(' . $buffer . ')';
});

$server = new SoapServer(null, [
    'uri' => 'http://localhost/server.php',
    'send_errors' => 1,
]);
$server->setClass('Service');
$server->handle($request);
echo "Not reached (main)\n";

?>
--EXPECT--
ob(<?xml version="1.0" encoding="UTF-8"?>
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/"><SOAP-ENV:Body><SOAP-ENV:Fault><faultcode>SOAP-ENV:Server</faultcode><faultstring>Cannot use "self" as a class alias as it is reserved</faultstring><detail>Constructor output
</detail></SOAP-ENV:Fault></SOAP-ENV:Body></SOAP-ENV:Envelope>
)
