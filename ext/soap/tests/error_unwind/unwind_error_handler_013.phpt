--TEST--
SOAP error handler: unwinding fatal error during a SoapClient call is not converted to a SoapFault with exceptions=false
--EXTENSIONS--
soap
zend_test
--FILE--
<?php

class TestSoapClient extends SoapClient {
    public function __doRequest($request, $location, $action, $version, $one_way = false, ?string $uriParserClass = null): string {
        /* Fatal error during a SoapClient call. With exceptions enabled, the
         * SOAP error handler converts fatal errors to a SoapFault. */
        zend_test_error_unwind(E_ERROR, 'test error');
        echo "Not reached (__doRequest)\n";
        return '';
    }
}

$client = new TestSoapClient(null, [
    'uri' => 'http://localhost/server.php',
    'location' => 'http://localhost/server.php',
    'exceptions' => false,
]);

try {
    $client->test();
    echo "Not reached (after call)\n";
} catch (SoapFault $e) {
    echo "Not reached (catch)\n";
}

echo "Done\n";

?>
--EXPECTF--
Fatal error: test error in %s on line %d
