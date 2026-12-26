--TEST--
SOAP error handler: unwinding fatal error in a from_xml callback during a SoapClient call is converted to a SoapFault
--EXTENSIONS--
soap
zend_test
--FILE--
<?php

class TestSoapClient extends SoapClient {
    public function __doRequest($request, $location, $action, $version, $one_way = false, ?string $uriParserClass = null): string {
        return <<<EOF
<?xml version="1.0" encoding="UTF-8"?>
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/" xmlns:ns1="http://localhost/server.php" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance"><SOAP-ENV:Body><ns1:testResponse><return xsi:type="ns1:book"><a>foo</a></return></ns1:testResponse></SOAP-ENV:Body></SOAP-ENV:Envelope>
EOF;
    }
}

function book_from_xml($xml) {
    /* Fatal error while decoding the response, after the request was made.
     * With exceptions enabled, the SOAP error handler converts fatal errors
     * to a SoapFault. */
    zend_test_error_unwind(E_ERROR, 'test error');
    echo "Not reached (from_xml)\n";
}

$client = new TestSoapClient(null, [
    'uri' => 'http://localhost/server.php',
    'location' => 'http://localhost/server.php',
    'exceptions' => true,
    'typemap' => [[
        'type_ns' => 'http://localhost/server.php',
        'type_name' => 'book',
        'from_xml' => 'book_from_xml',
    ]],
]);

try {
    $client->test();
    echo "Not reached (after call)\n";
} catch (SoapFault $e) {
    echo get_class($e), ": ", $e->getMessage(), "\n";
    var_dump($e->faultcode);
}

echo "Done\n";

?>
--EXPECT--
SoapFault: test error
string(6) "Client"
Done
