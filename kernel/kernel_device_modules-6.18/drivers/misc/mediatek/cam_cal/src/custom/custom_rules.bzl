def get_config_list(srcs):
    return ", ".join(["E(%s)" % src[:-2].split("/")[-1] for src in srcs])