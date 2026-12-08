--TEST--
ftps:// uses the crypto_method SSL context option on the control and data connections
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!function_exists("proc_open")) die("skip no proc_open");
if (!@stream_socket_server('tlsv1.3://127.0.0.1:0')) die("skip TLS 1.3 not available");
?>
--FILE--
<?php

include 'CertificateGenerator.inc';
$certificateGenerator = new CertificateGenerator();
$caFile = __DIR__ . '/ftps_crypto_method_ca.pem.tmp';
$certFile = __DIR__ . '/ftps_crypto_method.pem.tmp';
$peerName = 'ftps_crypto_method';
$certificateGenerator->saveCaCert($caFile);
$certificateGenerator->saveNewCertAsFileWithKey($peerName, $certFile);

$serverCode = <<<'CODE'
    $serverFlags = STREAM_SERVER_BIND | STREAM_SERVER_LISTEN;
    $serverCtx = stream_context_create(['ssl' => ['local_cert' => '%s']]);

    $server = stream_socket_server('tcp://127.0.0.1:0', $errno, $errstr, $serverFlags, $serverCtx);
    phpt_notify_server_start($server);

    // each client call opens a control connection; the transfer reports the protocol of both connections
    for ($i=0; $i < 6; $i++) {
        $control = stream_socket_accept($server, 3);
        fwrite($control, "220 Service ready\r\n");

        while (($line = fgets($control)) !== false) {
            $command = strtok($line, " \r\n");
            switch ($command) {
                case 'AUTH':
                    fwrite($control, "234 auth type accepted\r\n");
                    stream_socket_enable_crypto($control, true, STREAM_CRYPTO_METHOD_TLS_SERVER);
                    break;
                case 'USER':
                    fwrite($control, "230 User logged in\r\n");
                    break;
                case 'EPSV':
                    fwrite($control, "550 Extended passive mode not supported.\r\n");
                    break;
                case 'PASV':
                    $listener = stream_socket_server('tcp://127.0.0.1:0', $errno, $errstr, $serverFlags, $serverCtx);
                    $name = stream_socket_get_name($listener, false);
                    $port = (int) substr($name, strrpos($name, ':') + 1);
                    fwrite($control, sprintf("227 Entering Passive Mode. (127,0,0,1,%%d,%%d)\r\n", $port >> 8, $port & 255));
                    break;
                case 'RETR':
                case 'NLST':
                    $data = stream_socket_accept($listener, 3);
                    fwrite($control, "150 File status okay; about to open data connection\r\n");
                    stream_socket_enable_crypto($data, true, STREAM_CRYPTO_METHOD_TLS_SERVER);
                    fwrite($data, sprintf(
                        $command === 'RETR' ? 'control %%s, data %%s' : "control_%%s_data_%%s\r\n",
                        stream_get_meta_data($control)['crypto']['protocol'],
                        stream_get_meta_data($data)['crypto']['protocol']
                    ));
                    fclose($data);
                    fclose($listener);
                    fwrite($control, "226 Closing data Connection.\r\n");
                    break;
                case 'QUIT':
                    fwrite($control, "221 Bye\r\n");
                    break 2;
                default:
                    fwrite($control, "200 OK\r\n");
            }
        }
        fclose($control);
    }
CODE;
$serverCode = sprintf($serverCode, $certFile);

$clientCode = <<<'CODE'
    $sslOptions = [
        [],
        ['crypto_method' => STREAM_CRYPTO_METHOD_TLSv1_2_CLIENT],
        ['crypto_method' => STREAM_CRYPTO_METHOD_TLSv1_3_CLIENT],
    ];
    foreach ($sslOptions as $options) {
        $clientCtx = stream_context_create(['ssl' => $options + [
            'cafile' => '%s',
            'peer_name' => '%s',
        ]]);

        var_dump(file_get_contents('ftps://{{ ADDR }}/file', false, $clientCtx));
        var_dump(scandir('ftps://{{ ADDR }}/', SCANDIR_SORT_NONE, $clientCtx));
    }
CODE;
$clientCode = sprintf($clientCode, $caFile, $peerName);

include 'ServerClientTestCase.inc';
ServerClientTestCase::getInstance()->run($clientCode, $serverCode);
?>
--CLEAN--
<?php
@unlink(__DIR__ . '/ftps_crypto_method_ca.pem.tmp');
@unlink(__DIR__ . '/ftps_crypto_method.pem.tmp');
?>
--EXPECT--
string(29) "control TLSv1.2, data TLSv1.2"
array(1) {
  [0]=>
  string(28) "control_TLSv1.2_data_TLSv1.2"
}
string(29) "control TLSv1.2, data TLSv1.2"
array(1) {
  [0]=>
  string(28) "control_TLSv1.2_data_TLSv1.2"
}
string(29) "control TLSv1.3, data TLSv1.3"
array(1) {
  [0]=>
  string(28) "control_TLSv1.3_data_TLSv1.3"
}
