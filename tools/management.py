"""Create the local HTTPS identity once per pair. Back up this private header."""
import base64
import datetime as dt
import ipaddress
from pathlib import Path
import secrets

from cryptography import x509
from cryptography.hazmat.primitives import hashes, serialization as ser
from cryptography.hazmat.primitives.asymmetric import ec

header = Path(__file__).resolve().parents[1] / "src" / "management_key.h"


def generate():
    key = ec.generate_private_key(ec.SECP256R1())
    name = x509.Name([x509.NameAttribute(x509.NameOID.COMMON_NAME, "RangePair local dashboard")])
    ips = [x509.IPAddress(ipaddress.ip_address(x)) for x in ("192.168.4.1", "192.168.5.1")]
    now = dt.datetime.now(dt.timezone.utc)
    cert = (x509.CertificateBuilder().subject_name(name).issuer_name(name)
            .public_key(key.public_key()).serial_number(x509.random_serial_number())
            .not_valid_before(now-dt.timedelta(days=2)).not_valid_after(now+dt.timedelta(days=3650))
            .add_extension(x509.SubjectAlternativeName(ips), critical=False)
            .add_extension(x509.BasicConstraints(ca=False, path_length=None), critical=True)
            .add_extension(x509.ExtendedKeyUsage([x509.ExtendedKeyUsageOID.SERVER_AUTH]), critical=False)
            .sign(key, hashes.SHA256()))
    password = secrets.token_urlsafe(18)
    basic = base64.b64encode(("admin:"+password).encode()).decode()
    pem = cert.public_bytes(ser.Encoding.PEM).decode()
    private = key.private_bytes(ser.Encoding.PEM, ser.PrivateFormat.TraditionalOpenSSL,
                                ser.NoEncryption()).decode()
    digest = cert.fingerprint(hashes.SHA256())
    with header.open("x", encoding="ascii", newline="\n") as f:
        header.chmod(0o600)
        f.write(f'constexpr char dashPassword[]="{password}";\n')
        f.write(f'constexpr char dashAuth[]="Basic {basic}";\n')
        f.write(f'constexpr char dashCert[]=R"TLS({pem})TLS";\n')
        f.write(f'constexpr char dashKey[]=R"TLS({private})TLS";\n')
        f.write('constexpr uint8_t dashPin[]={'+','.join(map(str,digest))+'};\n')
    print("Local HTTPS identity created. Keep src/management_key.h private.")


if __name__ == "__main__":
    generate()
