import json
import sys

from ruamel.yaml import YAML


if __name__ == "__main__":
    yaml = YAML(typ="safe", pure=True)
    yaml.constructor.add_constructor("tag:yaml.org,2002:timestamp", type(yaml.constructor).construct_scalar)
    json.dump(yaml.load(sys.stdin), sys.stdout, allow_nan=False)
