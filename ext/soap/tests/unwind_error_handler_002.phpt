--TEST--
SOAP error handler clears exception before producing output - stacked ob handlers
--EXTENSIONS--
soap
--FILE--
<?php

/* Left in place */
ob_start(function ($buffer) {
    return 'ob1(' . $buffer . ')';
}, chunk_size: 1);

/* Discarded by soap_real_error_handler */
ob_start(function ($buffer) {
    return 'ob2(' . $buffer . ')';
});

use_soap_error_handler(true);
header_register_callback(function () {
    fwrite(STDERR, "stderr: header\n");
    echo "echo: header\n";
});
echo "echo: early\n";
eval("function f(): int|int {}");
echo "No reached\n";

?>
--EXPECT--
stderr: header
ob1(echo: header
)ob1(<?xml version="1.0" encoding="UTF-8"?>
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/"><SOAP-ENV:Body><SOAP-ENV:Fault><faultcode>SOAP-ENV:Server</faultcode><faultstring>Duplicate type int is redundant</faultstring><detail>echo: early
</detail></SOAP-ENV:Fault></SOAP-ENV:Body></SOAP-ENV:Envelope>
)ob1()
