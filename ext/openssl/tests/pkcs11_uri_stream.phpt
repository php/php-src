--TEST--
PKCS#11 URI: local_cert and local_pk options of the ssl stream context
--EXTENSIONS--
openssl
--SKIPIF--
<?php
require __DIR__ . '/Pkcs11Token.inc';
Pkcs11Token::skipIfNotSupported();
?>
--FILE--
<?php
/* Copyright Vincent Jardin 2026 vjardin@free.fr */

require __DIR__ . '/CertificateGenerator.inc';
require __DIR__ . '/Pkcs11Token.inc';

$certFile = __DIR__ . '/pkcs11_uri_stream.pem.tmp';
$otherFile = __DIR__ . '/pkcs11_uri_stream_other.pem.tmp';
$generator = new CertificateGenerator();
$generator->saveCaCert(__DIR__ . '/pkcs11_uri_stream_ca.pem.tmp');
$generator->saveNewCertAsFileWithKey('pkcs11-stream', $certFile);
$generator->saveNewCertAsFileWithKey('pkcs11-other', $otherFile);

$token = new Pkcs11Token('pkcs11_uri_stream');
$token->importKey($certFile, 'stream', 'A1');
$token->importCertificate($certFile, 'stream', 'A1');
$token->importKey($otherFile, 'other', 'A2');

$token->run(<<<'CODE'
<?php
$certFile = dirname(__DIR__) . '/pkcs11_uri_stream.pem.tmp';
$uri = 'pkcs11:token=PHP%20token;object=stream';
$uriWithPin = "$uri?pin-value=1234";

/* Both sides are in this process and have to verify the certificate of the other one. */
function connect(array $options, int $version = STREAM_CRYPTO_PROTO_TLSv1_3): void
{
    $context = stream_context_create(['ssl' => $options + [
        'cafile' => dirname(__DIR__) . '/pkcs11_uri_stream_ca.pem.tmp',
        'peer_name' => 'pkcs11-stream',
        'verify_peer' => true,
        'capture_peer_cert' => true,
        'min_proto_version' => $version,
        'max_proto_version' => $version,
    ]]);
    $listener = stream_socket_server('tcp://127.0.0.1:0', context: $context);
    $client = stream_socket_client(
        'tcp://' . stream_socket_get_name($listener, false), context: $context
    );
    $server = stream_socket_accept($listener);
    stream_set_blocking($client, false);
    stream_set_blocking($server, false);

    $sides = [
        [$client, STREAM_CRYPTO_METHOD_TLS_CLIENT],
        [$server, STREAM_CRYPTO_METHOD_TLS_SERVER],
    ];
    while ($sides) {
        foreach ($sides as $key => [$stream, $method]) {
            $result = stream_socket_enable_crypto($stream, true, $method);
            if ($result === false) {
                echo "Failed\n";
                return;
            }
            if ($result === true) {
                unset($sides[$key]);
            }
        }
    }

    stream_set_blocking($client, true);
    fwrite($server, 'Hello ' . openssl_x509_parse(
        stream_context_get_params($server)['options']['ssl']['peer_certificate']
    )['subject']['CN'] . "\n");
    echo stream_get_meta_data($client)['crypto']['protocol'], ': ', fgets($client);
}

echo "No PIN\n";
connect(['local_cert' => $uri]);

echo "\nWrong PIN\n";
connect(['local_cert' => $certFile, 'local_pk' => "$uri?pin-value=4321"]);

echo "\nUnknown certificate\n";
connect(['local_cert' => 'pkcs11:token=PHP%20token;object=unknown?pin-value=1234']);

echo "\nKey of another certificate\n";
connect([
    'local_cert' => $certFile,
    'local_pk' => 'pkcs11:token=PHP%20token;object=other?pin-value=1234',
]);

echo "\nCertificate and key\n";
connect(['local_cert' => $uriWithPin]);
connect(['local_cert' => $uriWithPin], STREAM_CRYPTO_PROTO_TLSv1_2);
connect(['local_cert' => $uri, 'local_pk' => $uri, 'passphrase' => '1234']);

/* The same key can be used by functions and streams. */
var_dump(openssl_sign('data', $signature, $uriWithPin, OPENSSL_ALGO_SHA256));
var_dump(openssl_verify('data', $signature, "file://$certFile", OPENSSL_ALGO_SHA256));

echo "\nKey\n";
connect(['local_cert' => $certFile, 'local_pk' => $uriWithPin]);

echo "\nCertificate\n";
connect(['local_cert' => $uri, 'local_pk' => $certFile]);

echo "\nKey and certificate string\n";
openssl_x509_export("file://$certFile", $cert);
connect(['local_cert' => $cert, 'local_pk' => $uriWithPin]);

echo "\nCertificate and key string\n";
connect(['local_cert' => $uri, 'local_pk' => file_get_contents($certFile)]);

echo "\nObjects\n";
connect([
    'local_cert' => openssl_x509_read($uri),
    'local_pk' => openssl_pkey_get_private($uriWithPin),
]);
connect(['local_cert' => $uri, 'local_pk' => openssl_pkey_get_private("file://$certFile")]);
CODE);
?>
--CLEAN--
<?php
require __DIR__ . '/Pkcs11Token.inc';
Pkcs11Token::clean('pkcs11_uri_stream');
@unlink(__DIR__ . '/pkcs11_uri_stream.pem.tmp');
@unlink(__DIR__ . '/pkcs11_uri_stream_other.pem.tmp');
@unlink(__DIR__ . '/pkcs11_uri_stream_ca.pem.tmp');
?>
--EXPECTF--
No PIN

Warning: stream_socket_enable_crypto(): Unable to set private key from PKCS#11 URI in %s on line %d
Failed

Wrong PIN

Warning: stream_socket_enable_crypto(): Unable to set private key from PKCS#11 URI in %s on line %d
Failed

Unknown certificate

Warning: stream_socket_enable_crypto(): Unable to set local cert from PKCS#11 URI in %s on line %d
Failed

Key of another certificate

Warning: stream_socket_enable_crypto(): Unable to set private key from PKCS#11 URI in %s on line %d
Failed

Certificate and key
TLSv1.3: Hello pkcs11-stream
TLSv1.2: Hello pkcs11-stream
TLSv1.3: Hello pkcs11-stream
bool(true)
int(1)

Key
TLSv1.3: Hello pkcs11-stream

Certificate
TLSv1.3: Hello pkcs11-stream

Key and certificate string
TLSv1.3: Hello pkcs11-stream

Certificate and key string
TLSv1.3: Hello pkcs11-stream

Objects
TLSv1.3: Hello pkcs11-stream
TLSv1.3: Hello pkcs11-stream
