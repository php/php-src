--TEST--
SOAP error handler: unwinding fatal error with send_errors=1 is logged once, without output buffer notice
--EXTENSIONS--
soap
zend_test
--INI--
log_errors=1
error_log=
display_errors=0
fatal_error_backtraces=Off
--FILE--
<?php
$request = <<<EOF
<?xml version="1.0" encoding="UTF-8"?>
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/" xmlns:ns1="http://localhost/server.php" xmlns:xsd="http://www.w3.org/2001/XMLSchema" xmlns:SOAP-ENC="http://schemas.xmlsoap.org/soap/encoding/" SOAP-ENV:encodingStyle="http://schemas.xmlsoap.org/soap/encoding/"><SOAP-ENV:Body><ns1:test/></SOAP-ENV:Body></SOAP-ENV:Envelope>
EOF;

class Service {
    public function test() {
        /* Fatal error in the service method. The fatal error is the only
         * error logged: sending the fault must not try to discard an output
         * buffer that was already discarded. */
        zend_test_error_unwind(E_ERROR, 'test error');
        echo "Not reached (test)\n";
    }
}

$server = new SoapServer(null, [
    'uri' => 'http://localhost/server.php',
    'send_errors' => 1,
]);
$server->setClass('Service');
$server->handle($request);
echo "Not reached (main)\n";

?>
--EXPECTF--
PHP Fatal error:  test error in %s on line %d
<?xml version="1.0" encoding="UTF-8"?>
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/"><SOAP-ENV:Body><SOAP-ENV:Fault><faultcode>SOAP-ENV:Server</faultcode><faultstring>test error</faultstring></SOAP-ENV:Fault></SOAP-ENV:Body></SOAP-ENV:Envelope>
