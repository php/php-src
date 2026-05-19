--TEST--
Closing the stream in the `session_remove_cb` callback triggers use after free
--EXTENSIONS--
openssl
--CLEAN--
<?php

@unlink(__DIR__ . DIRECTORY_SEPARATOR . 'close_in_session_remove_cb_UAF.pem.tmp');
?>
--FILE--
<?php

$certFile = __DIR__ . DIRECTORY_SEPARATOR . 'close_in_session_remove_cb_UAF.pem.tmp';

$serverCode = <<<'PHP'
$context = stream_context_create(['ssl' => [
    'local_cert' => '%s',
    'crypto_method' => STREAM_CRYPTO_METHOD_TLSv1_2_SERVER,
    'session_id_context' => 'audit-session-remove',
    'session_new_cb' => static function ($stream, $session): void {},
    'session_get_cb' => static function ($stream, string $sessionId) {
        return null;
    },
    'session_remove_cb' => static function ($stream, string $sessionId): void {
        fclose($stream);
    },
]]);

$server = stream_socket_server(
    'tls://127.0.0.1:0',
    $errno,
    $errstr,
    STREAM_SERVER_BIND | STREAM_SERVER_LISTEN,
    $context,
);
phpt_notify_server_start($server);
@stream_socket_accept($server, 10);
PHP;
$serverCode = sprintf($serverCode, $certFile);

/* The client does not trust the certificate, so the handshake fails and the
 * server removes the session while it is still accepting. */
$clientCode = <<<'PHP'
$context = stream_context_create(['ssl' => [
    'crypto_method' => STREAM_CRYPTO_METHOD_TLSv1_2_CLIENT,
]]);

@stream_socket_client(
    'tls://{{ ADDR }}',
    $errno,
    $errstr,
    10,
    STREAM_CLIENT_CONNECT,
    $context,
);
PHP;

require 'CertificateGenerator.inc';
$certificateGenerator = new CertificateGenerator();
$certificateGenerator->saveNewCertAsFileWithKey('audit_session_remove', $certFile);

include dirname(__DIR__, 2) . '/standard/tests/ServerClientTestCase.inc';
ServerClientTestCase::getInstance()->run($clientCode, $serverCode);

?>
--EXPECT--
