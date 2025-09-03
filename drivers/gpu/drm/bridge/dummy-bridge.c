// SPDX-License-Identifier: GPL-2.0-or-later
/*
 * Copyright (C) 2023 Renesas Electronics Corporation
 *
 * huailiang.li.xh@renesas.com
 */

#include <linux/gpio/consumer.h>
#include <linux/module.h>
#include <linux/of_device.h>
#include <linux/of_graph.h>
#include <linux/regulator/consumer.h>

#include <drm/drm_atomic_helper.h>
#include <drm/drm_bridge.h>
#include <drm/drm_crtc.h>
#include <drm/drm_print.h>
#include <drm/drm_probe_helper.h>


struct dummy_bridge_info {
	const struct drm_bridge_timings timings;
	unsigned int connector_type;
};

struct dummy_bridge {
	struct drm_bridge	bridge;
	struct drm_connector	connector;
	const struct dummy_bridge_info *info;

	u32			width;
	u32			height;
	u32			vrefresh;
};

static int dummy_bridge_connector_get_modes(struct drm_connector *connector)
{
	struct dummy_bridge *d_bridge = container_of(connector, struct dummy_bridge, connector);
	struct drm_display_mode *mode;

	mode = drm_cvt_mode(d_bridge->bridge.dev, d_bridge->width, d_bridge->height, d_bridge->vrefresh, false, false, false);
	mode->type |= DRM_MODE_TYPE_DRIVER | DRM_MODE_TYPE_PREFERRED;

	drm_mode_set_name(mode);
	drm_mode_probed_add(connector, mode);

	return 0;
}

static enum drm_mode_status
dummy_bridge_connector_mode_valid(struct drm_connector *connector,
		    struct drm_display_mode *mode)
{
	struct dummy_bridge *d_bridge = container_of(connector, struct dummy_bridge, connector);

	if(mode->hdisplay == d_bridge->width &&
		mode->vdisplay == d_bridge->height){
		return MODE_OK;	
	}

	return MODE_ERROR;
}

static const struct drm_connector_helper_funcs dummy_bridge_con_helper_funcs = {
	.get_modes	= dummy_bridge_connector_get_modes,
	.mode_valid	= dummy_bridge_connector_mode_valid,
};

static enum drm_connector_status
dummy_bridge_connector_detect(struct drm_connector *connector, bool force)
{
	/*	Dummy status, always connect. 
	 *	Remove is OK toos.
	 */
	return connector_status_connected;
}

static const struct drm_connector_funcs dummy_bridge_con_funcs = {
	.detect			= dummy_bridge_connector_detect,
	.fill_modes		= drm_helper_probe_single_connector_modes,
	.destroy		= drm_connector_cleanup,
	.reset			= drm_atomic_helper_connector_reset,
	.atomic_duplicate_state	= drm_atomic_helper_connector_duplicate_state,
	.atomic_destroy_state	= drm_atomic_helper_connector_destroy_state,
};

static int dummy_bridge_attach(struct drm_bridge *bridge,
				enum drm_bridge_attach_flags flags)
{
	struct dummy_bridge *d_bridge = container_of(bridge, struct dummy_bridge, bridge);
	int ret;

	if (!bridge->encoder) {
		DRM_ERROR("Dummy bridge: Lost encoder \n");
		return -ENODEV;
	}

	if (flags & DRM_BRIDGE_ATTACH_NO_CONNECTOR) {
		DRM_ERROR("Dummy bridge: Fix bridge driver to make connector optional!\n");
		return -EINVAL;
	}

	ret = drm_connector_init(bridge->dev, &d_bridge->connector,
					&dummy_bridge_con_funcs,
					DRM_MODE_CONNECTOR_VGA);
	if (ret) {
		DRM_ERROR("Dummy bridge: Failed to initialize connector\n");
		return ret;
	}

	drm_connector_helper_add(&d_bridge->connector,
				 &dummy_bridge_con_helper_funcs);

	ret = drm_connector_attach_encoder(&d_bridge->connector, bridge->encoder);
	if (ret) {
		DRM_ERROR("Dummy bridge: Attach connector to encoder failed.\n");
		drm_connector_cleanup(&d_bridge->connector);
		return ret;
	}

	DRM_INFO("Dummy bridge: Attached.\n");

	return 0;
}

static void dummy_bridge_enable(struct drm_bridge *bridge)
{
	DRM_INFO("Dummy bridge: Enabled.\n");
}

static void dummy_bridge_disable(struct drm_bridge *bridge)
{
	DRM_INFO("Dummy bridge: Disabled.\n");
}

static const struct drm_bridge_funcs dummy_bridge_funcs = {
	.attach		= dummy_bridge_attach,
	.enable		= dummy_bridge_enable,
	.disable	= dummy_bridge_disable,
};

static int dummy_bridge_probe(struct platform_device *pdev)
{
	struct dummy_bridge *d_bridge;

	d_bridge = devm_kzalloc(&pdev->dev, sizeof(struct dummy_bridge), GFP_KERNEL);
	if (!d_bridge)
		return -ENOMEM;
	platform_set_drvdata(pdev, d_bridge);

	d_bridge->info = of_device_get_match_data(&pdev->dev);

	/* User could set target resolution in dts. */
	of_property_read_u32(pdev->dev.of_node, "width", &d_bridge->width);
	of_property_read_u32(pdev->dev.of_node, "height", &d_bridge->height);

	if (d_bridge->width == 0 || d_bridge->height == 0) {
	d_bridge->width = 1920;
	d_bridge->height = 1080;
	}

	of_property_read_u32(pdev->dev.of_node, "vsync-freq", &d_bridge->vrefresh);
	if(d_bridge->vrefresh ==0)
	d_bridge->vrefresh = 60;

	/* Register the bridge. */
	d_bridge->bridge.funcs = &dummy_bridge_funcs;
	d_bridge->bridge.of_node = pdev->dev.of_node;
	d_bridge->bridge.timings = &d_bridge->info->timings;

	drm_bridge_add(&d_bridge->bridge);

	DRM_INFO("Dummy bridge probed.\n");
	return 0;
}

static int dummy_bridge_remove(struct platform_device *pdev)
{
	struct dummy_bridge *d_bridge = platform_get_drvdata(pdev);

	drm_bridge_remove(&d_bridge->bridge);

	return 0;
}

static const struct dummy_bridge_info dummy_bridge_info = {
	.connector_type = DRM_MODE_CONNECTOR_VGA,
	.timings = {0,0,0,false},
};

static const struct of_device_id dummy_bridge_match[] = {
	{
		.compatible = "dummy-bridge",
		.data = &dummy_bridge_info,
	}
};
MODULE_DEVICE_TABLE(of, dummy_bridge_match);

static struct platform_driver dummy_bridge_driver = {
	.probe	= dummy_bridge_probe,
	.remove	= dummy_bridge_remove,
	.driver		= {
		.name		= "dummy-bridge",
		.of_match_table	= dummy_bridge_match,
	},
};
module_platform_driver(dummy_bridge_driver);

MODULE_AUTHOR("Huailiang Li <Huailiang.li.xh@renesas.com>");
MODULE_DESCRIPTION("Dummy DRM bridge driver");
MODULE_LICENSE("GPL");