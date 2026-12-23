--TEST--
SOAP error handler: fault is sent when an E_UNWIND error unwinds through the service class instantiation
--EXTENSIONS--
soap
--FILE--
<?php
$request = <<<EOF
<?xml version="1.0" encoding="UTF-8"?>
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/" xmlns:ns1="http://localhost/server.php" xmlns:xsd="http://www.w3.org/2001/XMLSchema" xmlns:SOAP-ENC="http://schemas.xmlsoap.org/soap/encoding/" SOAP-ENV:encodingStyle="http://schemas.xmlsoap.org/soap/encoding/"><SOAP-ENV:Body><ns1:test/></SOAP-ENV:Body></SOAP-ENV:Envelope>
EOF;

spl_autoload_register(function ($class) {
    /* Throws an UnwindExit */
    class_alias('stdClass', 'self');
    echo "Not reached (autoloader)\n";
});

class Service {
    /* Evaluated when SoapServer::handle() instantiates the class */
    public $prop = Missing::VALUE;

    public function __construct() {
        echo "Not reached (constructor)\n";
    }

    public function test() {
        echo "Not reached (test)\n";
    }
}

$server = new SoapServer(null, [
    'uri' => 'http://localhost/server.php',
    'send_errors' => 0,
]);
$server->setClass('Service');
$server->handle($request);
echo "Not reached (main)\n";

?>
--EXPECT--
<?xml version="1.0" encoding="UTF-8"?>
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/"><SOAP-ENV:Body><SOAP-ENV:Fault><faultcode>SOAP-ENV:Server</faultcode><faultstring>Internal Error</faultstring></SOAP-ENV:Fault></SOAP-ENV:Body></SOAP-ENV:Envelope>
