--TEST--
SOAP error handler: unwinding fatal error during a SoapClient call is converted to a SoapFault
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
    'exceptions' => true,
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
