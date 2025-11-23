import * as m from 'zigbee-herdsman-converters/lib/modernExtend';

export default {
    zigbeeModel: ['CDM01'],
    model: 'CDM01',
    vendor: 'ART',
    description: 'Capteur Domestique Multirôle',

    extend: [
        // This tells Z2M the endpoint mapping of the device
        m.deviceEndpoints({
            endpoints: {
                "1": 1,   // PIR
                "2": 2,   // Temp/Humidity
                "10": 10, // Relay
            }
        }),

        // PIR (endpoint 1)
        m.occupancy({ endpointNames: ["1"] }),

        // Battery (endpoint 1 or 2 depending on your choice — keep it on 1)
        m.battery({ endpointNames: ["1"] }),

        // Relay (endpoint 10)
        m.onOff({
            powerOnBehavior: false,
            endpointNames: ["10"],
        }),

        // Temperature (endpoint 2)
        m.temperature({
            endpointNames: ["2"],
        }),

        // Humidity (endpoint 2)
        m.humidity({
            endpointNames: ["2"],
        }),
    ],
};
