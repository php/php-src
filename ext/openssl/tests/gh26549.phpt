--TEST--
GH-26549 (Double free when an invalid SNI_server_certs entry follows a valid one)
--EXTENSIONS--
openssl
--FILE--
<?php
$certFile = __DIR__ . DIRECTORY_SEPARATOR . 'gh26549.pem.tmp';

include 'CertificateGenerator.inc';
$certificateGenerator = new CertificateGenerator();
$certificateGenerator->saveNewCertAsFileWithKey('a.test', $certFile);

foreach ([null, "invalid\0path"] as $invalid) {
    $context = stream_context_create(['ssl' => [
        'SNI_server_certs' => ['a.test' => $certFile, 'b.test' => $invalid],
    ]]);
    $server = stream_socket_server('tcp://127.0.0.1:0', context: $context);
    $client = stream_socket_client('tcp://' . stream_socket_get_name($server, false));
    $conn = stream_socket_accept($server);
    stream_set_blocking($conn, false);
    var_dump(stream_socket_enable_crypto($conn, true, STREAM_CRYPTO_METHOD_TLS_SERVER));
    fclose($conn);
}
?>
--CLEAN--
<?php
@unlink(__DIR__ . DIRECTORY_SEPARATOR . 'gh26549.pem.tmp');
?>
--EXPECTF--
Warning: stream_socket_enable_crypto(): SNI_server_certs options values must be of type array|string in %s on line %d
bool(false)

Warning: stream_socket_enable_crypto(): Path for SNI_server_certs in ssl stream context option must not contain any null bytes in %s on line %d

Warning: stream_socket_enable_crypto(): Failed setting local cert chain file `invalid%S in %s on line %d
bool(false)
