--TEST--
SoapServer::handle(): exit() in a SOAP header method
--EXTENSIONS--
soap
--FILE--
<?php
$request = <<<EOF
<?xml version="1.0" encoding="UTF-8"?>
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/" xmlns:ns1="http://localhost/server.php" xmlns:xsd="http://www.w3.org/2001/XMLSchema" xmlns:SOAP-ENC="http://schemas.xmlsoap.org/soap/encoding/" SOAP-ENV:encodingStyle="http://schemas.xmlsoap.org/soap/encoding/"><SOAP-ENV:Header><ns1:auth>secret</ns1:auth></SOAP-ENV:Header><SOAP-ENV:Body><ns1:test/></SOAP-ENV:Body></SOAP-ENV:Envelope>
EOF;

class Service {
    public function __destruct() {
        echo "Destructor\n";
    }

    public function auth($token) {
        echo "Header output\n";
        exit("Exit\n");
    }

    public function test() {
        echo "Not reached (test)\n";
    }
}

register_shutdown_function(function () {
    echo "Shutdown\n";
});

$server = new SoapServer(null, ['uri' => 'http://localhost/server.php']);
$server->setClass('Service');
$server->handle($request);
echo "Not reached (main)\n";

?>
--EXPECT--
Header output
Exit
Destructor
Shutdown
