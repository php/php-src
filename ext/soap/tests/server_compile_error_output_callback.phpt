--TEST--
SoapServer: output callback can compile and autoload after a compile error
--EXTENSIONS--
soap
--FILE--
<?php
spl_autoload_register(function ($class) {
    eval("class $class {}");
});

ob_start(function ($buffer) {
    return eval('return $buffer;') . (class_exists('Autoloaded') ? "autoloaded\n" : "not autoloaded\n");
}, 1);

class Service {
    function test() {
        eval('break;');
    }
}

$server = new SoapServer(null, ['uri' => 'http://testuri.org']);
$server->setClass('Service');
$server->handle(<<<XML
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/">
  <SOAP-ENV:Body>
    <ns1:test xmlns:ns1="http://testuri.org"/>
  </SOAP-ENV:Body>
</SOAP-ENV:Envelope>
XML);
?>
--EXPECT--
<?xml version="1.0" encoding="UTF-8"?>
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/"><SOAP-ENV:Body><SOAP-ENV:Fault><faultcode>SOAP-ENV:Server</faultcode><faultstring>'break' not in the 'loop' or 'switch' context</faultstring></SOAP-ENV:Fault></SOAP-ENV:Body></SOAP-ENV:Envelope>
autoloaded
autoloaded
