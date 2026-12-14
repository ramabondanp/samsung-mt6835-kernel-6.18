import os

__DEBUG_MODE__ = True

class MyEnum:
    def __init__(self, name):
        self.name = name
        self.enums = {}

    def append(self, key, value):
        self.enums[key] = value

    def __len__(self):
        return len(self.enums)

    def __repr__(self):
        return "{}: {}".format(self.name, str(self.enums))


def ErrorDebugger(msg):
    if __DEBUG_MODE__:
        raise RuntimeError(msg)
    return False

def config_checker(alps_root, ddk_dir):
    config_enabled = False
    fragment_count = 0
    ddk_root = os.path.join(alps_root, "vendor/mediatek/kernel_modules/gpu", ddk_dir)
    for root, _, files in os.walk(ddk_root):
        for file in files:
            if not file.endswith(".fragment"):
                continue
            fragment_count += 1
            with open(os.path.join(ddk_root, root, file), "r", encoding="utf-8") as fp:
                for line in fp.read().splitlines():
                    if line.startswith("CONFIG_MALI_MTK_ADVANCE_TIMELINE_DEBUG") and "=" in line:
                        print(file, line)
                        if line.endswith("y"):
                            config_enabled = True
    if fragment_count == 0:
        return ErrorDebugger("Not found any fragment file at " + ddk_root)
    return config_enabled

def parse_enum_formal(file_path, mtk_timeline_enum_dict, mtk_timeline_enum_str_dict):
    current_enum = None
    with open(file_path, "r", encoding="utf-8") as fp:
        for line in fp.read().splitlines():
            line = line.strip()
            # print(line)
            if line.startswith("/*") or line.startswith("*/") or line.startswith("*") or line.startswith("#"):
                continue
            if line.startswith("enum") and line.endswith("{"):
                class_name = line.split()[1].replace("kbase_", "")
                current_enum = MyEnum(class_name)
            elif line.startswith("static const char") and line.endswith("{"):
                class_name = line.split("*")[1].split("[")[0]
                current_enum = MyEnum(class_name)
            elif current_enum is not None and ";" in line:
                if current_enum.name.startswith("mtk") and current_enum.name.endswith("str"):
                    mtk_timeline_enum_str_dict[current_enum.name] = current_enum
                elif current_enum.name.startswith("mtk"):
                    mtk_timeline_enum_dict[current_enum.name] = current_enum
                # print(current_enum)
                current_enum = None
            elif current_enum is not None and len(line):
                line = line.split(",")[0]
                if "=" in line:
                    current_enum.append(line.split("=")[0].strip(), int(line.split("=")[1].strip()))
                else:
                    current_enum.append(line, len(current_enum))

def parse_enum_macro(file_path, mtk_timeline_enum_dict, keyword, name):
    current_enum = None
    with open(file_path, "r", encoding="utf-8") as fp:
        for line in fp.read().splitlines():
            line = line.strip()
            # print(line)
            if line.startswith("/*") or line.startswith("*/") or line.startswith("*") or line.startswith("#"):
                continue
            if line.startswith(keyword):
                class_name = name
                if class_name not in mtk_timeline_enum_dict:
                    current_enum = MyEnum(class_name)
                    mtk_timeline_enum_dict[current_enum.name] = current_enum
                    # print(current_enum.name)
                current_enum.append(line.split("(")[1].split(")")[0], len(current_enum))

def run_checker(alps_root, ddk_dir):
    if not config_checker(alps_root, ddk_dir):
        print("Config not enable in any platform, skip checking.")
        return True

    kernel_ddk_path = "vendor/mediatek/kernel_modules/gpu/{}/drivers/gpu/arm/midgard/".format(ddk_dir)
    user_ddk_path = "vendor/mediatek/proprietary/hardware/{}/product/".format(ddk_dir)

    if not os.path.exists(os.path.join(alps_root, user_ddk_path, "csffirmware/src/trace/mali_csffw_timeline.c")):
        print("Warning: mali_csffw_timeline.c not found, skip checking.")
        return True

    current_enum = None
    target_enum_dict = {}
    mtk_timeline_enum_dict = {}
    mtk_timeline_enum_str_dict = {}

    with open(os.path.join(alps_root, user_ddk_path, "csffirmware/src/trace/mali_csffw_timeline.c"), "r", encoding="utf-8") as fp:
        for line in fp.read().splitlines():
            line = line.strip()
            # print(line)
            if line.startswith("#define"):
                current_enum = None
            if line.startswith("/*") or line.startswith("*/") or line.startswith("*") or line.startswith("#"):
                continue
            if line.startswith("enum") and line.endswith("{"):
                class_name = line.split()[1].replace("csffw_", "")
                if class_name in target_enum_dict:
                    return ErrorDebugger(class_name, str(target_enum_dict.keys()))

                current_enum = MyEnum(class_name)
            elif line.startswith("ENUM_DESC") and line.endswith("\\"):
                class_name = line.split("(")[1].split(",")[0]
                if class_name not in target_enum_dict:
                    current_enum = MyEnum(class_name)
                    target_enum_dict[current_enum.name] = current_enum
                    # print(current_enum.name)
                current_enum.append(line.split()[1].split(")")[0], len(current_enum))
            elif current_enum is not None and ";" in line:
                # print(current_enum)
                target_enum_dict[current_enum.name] = current_enum
                current_enum = None
            elif current_enum is not None and len(line):
                line = line.replace(",", "")
                if "=" in line:
                    current_enum.append(line.split("=")[0].strip(), int(line.split("=")[1].strip()))
                else:
                    current_enum.append(line, len(current_enum))

    parse_enum_formal(os.path.join(alps_root, kernel_ddk_path, "csf/mali_kbase_csf_tl_reader.c"),
                      mtk_timeline_enum_dict, mtk_timeline_enum_str_dict)

    # raise RuntimeError("{} {}".format(str(mtk_timeline_enum_dict), str(target_enum_dict)))
    for key, current_enum in mtk_timeline_enum_dict.items():
        # print("\n", current_enum)
        search_name = current_enum.name.replace("mtk_", "")
        if search_name not in target_enum_dict:
            return ErrorDebugger("{} not found in {}".format(search_name, str(target_enum_dict.keys())))

        target_enum = target_enum_dict[search_name]
        for enum in target_enum.enums:
            mapped_enum = enum.replace("CSFFW_", "MTK_")
            if mapped_enum not in current_enum.enums or target_enum.enums[enum] != current_enum.enums[mapped_enum]:
                return ErrorDebugger("Mismatch found in {} for {}: {} != {}".format(search_name, enum, str(target_enum), str(current_enum)))

    parse_enum_formal(os.path.join(alps_root, kernel_ddk_path, "tl/mali_kbase_tracepoints.h"),
                      mtk_timeline_enum_dict, mtk_timeline_enum_str_dict)

    parse_enum_macro(os.path.join(alps_root, kernel_ddk_path, "backend/gpu/mali_kbase_pm_l2_states.h"),
                     mtk_timeline_enum_dict, "KBASEP_L2_STATE", "mtk_tl_l2_state")

    parse_enum_macro(os.path.join(alps_root, kernel_ddk_path, "backend/gpu/mali_kbase_pm_mcu_states.h"),
                     mtk_timeline_enum_dict, "KBASEP_MCU_STATE", "mtk_tl_mcu_state")

    if __DEBUG_MODE__:
        for enum in mtk_timeline_enum_dict.values():
            print(enum, "\n")
        for enum in mtk_timeline_enum_str_dict.values():
            print(enum, "\n")

    for key, current_enum in mtk_timeline_enum_str_dict.items():
        search_name = current_enum.name.replace("_str", "")
        if search_name not in mtk_timeline_enum_dict:
            return ErrorDebugger("{} not found in {}".format(search_name, str(mtk_timeline_enum_dict.keys())))

        if len(mtk_timeline_enum_dict[search_name]) != len(current_enum):
            return ErrorDebugger("Mismatch str found in {}, {} != {}".format(search_name, mtk_timeline_enum_dict[search_name], current_enum))

        for key, value in current_enum.enums.items():
            key = key.replace("\"", "").upper()
            for enum_key, enum_value in mtk_timeline_enum_dict[search_name].enums.items():
                if value == enum_value:
                    if key not in enum_key:
                        return ErrorDebugger("Mismatch str found in {}, {} != {}".format(search_name, key, enum_key))

    return True

if __name__ == "__main__":
    ddk_dir = os.path.dirname(os.path.abspath(__file__)).split("vendor/mediatek/kernel_modules/gpu/")[1].split("drivers")[0]

    alps_root = []
    for dir in os.getcwd().split("/"):
        alps_root.append(dir)
        if dir.startswith("alps"):
            break
    alps_root.append("merged")
    alps_root = "/".join(alps_root)

    if run_checker(alps_root, ddk_dir):
        print("MTK CSFFW Timeline Enum Checker checked successfully.")
    else:
        raise RuntimeError("MTK CSFFW Timeline Enum Checker failed.")
