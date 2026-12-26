--TEST--
SOAP error handler clears exception before producing output
--CREDITS--
iliaal
--EXTENSIONS--
soap
--FILE--
<?php

use_soap_error_handler(true);
header_register_callback(function () {
    fwrite(STDERR, "stderr: header\n");
    echo "echo: header\n";
});
eval("function f(): int|int {}");
echo "No reached\n";

?>
--EXPECT--
stderr: header
echo: header
<?xml version="1.0" encoding="UTF-8"?>
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/"><SOAP-ENV:Body><SOAP-ENV:Fault><faultcode>SOAP-ENV:Server</faultcode><faultstring>Duplicate type int is redundant</faultstring></SOAP-ENV:Fault></SOAP-ENV:Body></SOAP-ENV:Envelope>
