--TEST--
GH-7797 (SSL context options for in memory cert and pk)
--EXTENSIONS--
openssl
--FILE--
<?php
/* Copyright Vincent Jardin 2026 vjardin@free.fr */

require __DIR__ . '/CertificateGenerator.inc';

/* The client and the server are in this process. The client verifies the certificate. */
function connect(string $name, array $options): void
{
    echo "$name:";

    $listener = stream_socket_server(
        'tcp://127.0.0.1:0', context: stream_context_create(['ssl' => $options])
    );
    $client = stream_socket_client(
        'tcp://' . stream_socket_get_name($listener, false),
        context: stream_context_create(['ssl' => [
            'cafile' => __DIR__ . '/gh7797_ca.pem.tmp',
            'peer_name' => 'gh7797',
            'capture_peer_cert_chain' => true,
        ]])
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
                return;
            }
            if ($result === true) {
                unset($sides[$key]);
            }
        }
    }

    $chain = stream_context_get_params($client)['options']['ssl']['peer_certificate_chain'];
    echo ' ', count($chain), " certificate(s)\n";
}

$certFile = __DIR__ . '/gh7797_cert.pem.tmp';
$keyFile = __DIR__ . '/gh7797_key.pem.tmp';
$config = ['config' => CertificateGenerator::CONFIG];

$generator = new CertificateGenerator();
$generator->saveCaCert(__DIR__ . '/gh7797_ca.pem.tmp');
$generator->saveNewCertAndKey('gh7797', $certFile, $keyFile);
$ca = $generator->getCaCert();
$cert = file_get_contents($certFile);
$key = file_get_contents($keyFile);
openssl_pkey_export($key, $encryptedKey, 'secret', $config);
openssl_pkey_export(openssl_pkey_new($config), $otherKey, null, $config);
$certObject = openssl_x509_read($cert);
$keyObject = openssl_pkey_get_private($key);
$broken = "-----BEGIN CERTIFICATE-----\nAAAA\n-----END CERTIFICATE-----\n";

openssl_pkcs12_export($cert, $pkcs12, $key, 'secret');
openssl_pkcs12_read($pkcs12, $store, 'secret');

connect('Certificate and key', ['local_cert' => $cert, 'local_pk' => $key]);
connect('PKCS#12', ['local_cert' => $store['cert'], 'local_pk' => $store['pkey']]);
connect('One string', ['local_cert' => $cert . $key]);
connect('Key first', ['local_cert' => $key . $cert]);
connect('Text before', ['local_cert' => "Subject: gh7797\n$cert", 'local_pk' => "Key:\n$key"]);
connect('Chain', ['local_cert' => $cert . $ca, 'local_pk' => $key]);
connect('Chain and key', ['local_cert' => $cert . $ca . $key]);
connect('Encrypted key', [
    'local_cert' => $cert, 'local_pk' => $encryptedKey, 'passphrase' => 'secret',
]);
connect('Certificate file', ['local_cert' => $certFile, 'local_pk' => $key]);
connect('Key file', ['local_cert' => $cert, 'local_pk' => $keyFile]);
connect('file://', ['local_cert' => "file://$certFile", 'local_pk' => "file://$keyFile"]);
connect('Objects', ['local_cert' => $certObject, 'local_pk' => $keyObject]);
connect('Certificate object', ['local_cert' => $certObject, 'local_pk' => $key]);
connect('Key object', ['local_cert' => $cert . $ca, 'local_pk' => $keyObject]);

connect('Wrong passphrase', [
    'local_cert' => $cert, 'local_pk' => $encryptedKey, 'passphrase' => 'wrong',
]);
connect('No key', ['local_cert' => $cert]);
connect('No certificate', ['local_cert' => $key]);
connect('Other key', ['local_cert' => $cert, 'local_pk' => $otherKey]);
connect('Broken certificate', ['local_cert' => $broken, 'local_pk' => $key]);
connect('Broken chain', ['local_cert' => $cert . $broken, 'local_pk' => $key]);
connect('No key for an object', ['local_cert' => $certObject]);
connect('Other key object', [
    'local_cert' => $certObject, 'local_pk' => openssl_pkey_get_private($otherKey),
]);
connect('Public key object', [
    'local_cert' => $certObject, 'local_pk' => openssl_pkey_get_public($cert),
]);
connect('Missing file://', ['local_cert' => "file://$certFile.missing"]);

ini_set('open_basedir', __DIR__);
connect('file:// and open_basedir', ['local_cert' => 'file://' . dirname(__DIR__) . '/gh7797.pem']);
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/gh7797_ca.pem.tmp');
@unlink(__DIR__ . '/gh7797_cert.pem.tmp');
@unlink(__DIR__ . '/gh7797_key.pem.tmp');
?>
--EXPECTF--
Certificate and key: 1 certificate(s)
PKCS#12: 1 certificate(s)
One string: 1 certificate(s)
Key first: 1 certificate(s)
Text before: 1 certificate(s)
Chain: 2 certificate(s)
Chain and key: 2 certificate(s)
Encrypted key: 1 certificate(s)
Certificate file: 1 certificate(s)
Key file: 1 certificate(s)
file://: 1 certificate(s)
Objects: 1 certificate(s)
Certificate object: 1 certificate(s)
Key object: 2 certificate(s)
Wrong passphrase:
Warning: stream_socket_enable_crypto(): Unable to set private key from PEM string in %s on line %d
No key:
Warning: stream_socket_enable_crypto(): Unable to set private key from PEM string in %s on line %d
No certificate:
Warning: stream_socket_enable_crypto(): Unable to set local cert from PEM string in %s on line %d
Other key:
Warning: stream_socket_enable_crypto(): Unable to set private key from PEM string in %s on line %d
Broken certificate:
Warning: stream_socket_enable_crypto(): Unable to set local cert from PEM string in %s on line %d
Broken chain:
Warning: stream_socket_enable_crypto(): Unable to set local cert from PEM string in %s on line %d
No key for an object:
Warning: stream_socket_enable_crypto(): local_pk must be set if local_cert is an OpenSSLCertificate object in %s on line %d
Other key object:
Warning: stream_socket_enable_crypto(): Unable to set private key from OpenSSLAsymmetricKey object in %s on line %d
Public key object:
Warning: stream_socket_enable_crypto(): Unable to set private key from OpenSSLAsymmetricKey object in %s on line %d
Missing file://:
Warning: stream_socket_enable_crypto(): Unable to set local cert chain file `file://%s'; Check that your cafile/capath settings include details of your certificate and its issuer in %s on line %d
file:// and open_basedir:
Warning: stream_socket_enable_crypto(): open_basedir restriction in effect. File(%s) is not within the allowed path(s): (%s) in %s on line %d

Warning: stream_socket_enable_crypto(): Unable to get real path of certificate file `file://%s' in %s on line %d
