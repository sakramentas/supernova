#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""Prints the certificates that Supernova trusts, as C code for BearSSL.

    pip install certifi cryptography
    python3 tools/build/make-trust-anchors.py > src/host/net/roots.c

They are Mozilla's list, as the package certifi has it, without those that have ended and without
kinds of keys that BearSSL does not know.
"""

from __future__ import annotations

from datetime import datetime, timezone
from pathlib import Path

import certifi
from cryptography import x509
from cryptography.hazmat.primitives.asymmetric import ec, rsa
from cryptography.hazmat.primitives.serialization import Encoding, PublicFormat

CURVES = {"secp256r1": 23, "secp384r1": 24, "secp521r1": 25}  # their numbers in TLS
MAX_RSA_BITS = 4096
BYTES_PER_LINE = 16


def c_bytes(name: str, data: bytes) -> str:
    lines = [data[i : i + BYTES_PER_LINE] for i in range(0, len(data), BYTES_PER_LINE)]
    body = ",\n".join("\t" + ", ".join(f"0x{byte:02X}" for byte in line) for line in lines)
    return f"static const unsigned char {name}[] = {{\n{body}\n}};\n"


def big_endian(number: int) -> bytes:
    return number.to_bytes((number.bit_length() + 7) // 8, "big")


def pointer(name: str) -> str:
    return f"(unsigned char *){name}, sizeof {name}"


def key_code(key: object, index: int) -> tuple[list[str], str] | None:
    """The tables of a public key and its initialiser, or None if BearSSL cannot use it."""
    if isinstance(key, rsa.RSAPublicKey) and key.key_size <= MAX_RSA_BITS:
        numbers = key.public_numbers()
        modulus, exponent = f"N{index}", f"E{index}"
        tables = [
            c_bytes(modulus, big_endian(numbers.n)),
            c_bytes(exponent, big_endian(numbers.e)),
        ]
        value = f"{{ .rsa = {{ {pointer(modulus)}, {pointer(exponent)} }} }}"
        return tables, f"{{ BR_KEYTYPE_RSA, {value} }}"
    if isinstance(key, ec.EllipticCurvePublicKey) and key.curve.name in CURVES:
        point = f"Q{index}"
        data = key.public_bytes(Encoding.X962, PublicFormat.UncompressedPoint)
        value = f"{{ .ec = {{ {CURVES[key.curve.name]}, {pointer(point)} }} }}"
        return [c_bytes(point, data)], f"{{ BR_KEYTYPE_EC, {value} }}"
    return None


def main() -> None:
    now = datetime.now(timezone.utc)
    certificates = x509.load_pem_x509_certificates(Path(certifi.where()).read_bytes())
    tables: list[str] = []
    rows: list[str] = []
    for certificate in certificates:
        if certificate.not_valid_after_utc <= now:
            continue
        index = len(rows)
        key = key_code(certificate.public_key(), index)
        if key is None:
            continue
        tables += [*key[0], c_bytes(f"D{index}", certificate.subject.public_bytes())]
        rows.append(f"\t{{ {{ {pointer(f'D{index}')} }}, BR_X509_TA_CA, {key[1]} }},")

    print(
        f"/* The roots of trust for TLS: Mozilla's list from certifi {certifi.__version__}, "
        f"{len(rows)} roots. Made by tools/build/make-trust-anchors.py */"
    )
    print("#include <bearssl.h>\n")
    print("\n".join(tables))
    print("const br_x509_trust_anchor net_roots[] = {")
    print("\n".join(rows))
    print("};\nconst unsigned net_roots_n = sizeof net_roots / sizeof *net_roots;")


if __name__ == "__main__":
    main()
