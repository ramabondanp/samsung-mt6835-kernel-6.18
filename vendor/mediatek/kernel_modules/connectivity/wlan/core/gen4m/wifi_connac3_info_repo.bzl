def _wifi_info_repo_impl(repository_ctx):
    #makefile_path = repository_ctx.path("Makefile")
    out_bzl = "wifi_connac3_info.bzl"

    # Get main_temp.py path (copied from tool_files to sandbox)
    print("tool_files list:")
    for f in repository_ctx.attr.tool_files:
        print("  tool_file: %s, sandbox path: %s" % (f, repository_ctx.path(f)))
    gen_module_info_py = None
    for f in repository_ctx.attr.tool_files:
        if repository_ctx.path(f).basename == "gen_module_info.py":
            gen_module_info_py = repository_ctx.path(f)
            print("Found gen_module_info.py path: %s" % gen_module_info_py)
            break
    if not gen_module_info_py:
        fail("gen_module_info.py not found, please declare gen_module_info.py in the tool_files parameter of WORKSPACE")

    # Call external python script to generate wifi_info.bzl
    # Get absolute path of sandbox working directory
    # repo_dir = str(repository_ctx.path("gen_module_info.py"))
    repo_dir = gen_module_info_py.dirname
    print("repo_dir path: %s" % repo_dir)
    print("out_bzl path: %s" % out_bzl)
    result = repository_ctx.execute([
        "python3",
        gen_module_info_py,
        "--workdir", repo_dir,
        "--out", out_bzl,
    ])
    print("gen_module_info.py stdout:\n%s" % result.stdout)
    print("gen_module_info.py stderr:\n%s" % result.stderr)
    if result.return_code != 0:
        fail("gen_module_info.py parsing failed: %s" % result.stderr)

    bzl_content = repository_ctx.read(out_bzl)
    for key in repository_ctx.attr.additional_values:
        value = repository_ctx.attr.additional_values[key]
        bzl_content += '{} = "{}"\n'.format(key, value)

    repository_ctx.file(out_bzl, bzl_content, executable=False)

    repository_ctx.file("BUILD", """
load("@bazel_skylib//:bzl_library.bzl", "bzl_library")
bzl_library(
    name = "wifi_info_dict",
    srcs = ["wifi_info.bzl"],
    visibility = ["//visibility:public"],
)
""", executable=False)

wifi_connac3_info_repo = repository_rule(
    implementation = _wifi_info_repo_impl,
    local = True,
    attrs = {
        "tool_files": attr.label_list(allow_files = True, mandatory = True),
        "additional_values": attr.string_dict(default = {}),
    },
)
